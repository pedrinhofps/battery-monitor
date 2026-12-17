"""Test cached driver exports with a disposable sysfs tree and private D-Bus."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
context = GLib.MainContext.default()
power = "org.freedesktop.UPower"
props = "org.freedesktop.DBus.Properties"
api = "org.batterymonitor.Monitor1"
mac = "AB:CD:EF:00:01:02"
ps = "ps-controller-battery-" + mac.lower()
serial = "A1-B2-C3-D4"


class Power(dbus.service.Object):
    @dbus.service.method(power, out_signature="ao")
    def EnumerateDevices(self):
        return ["/org/freedesktop/UPower/devices/mouse"]


class Peripheral(dbus.service.Object):
    native = ""
    level = 34.
    vendor = "Logitech"
    serial = serial

    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        return dict(Type=dbus.UInt32(5), IsPresent=True, PowerSupply=False, Model="Twin",
                    NativePath=self.native, Percentage=self.level, Serial=self.serial, Vendor=self.vendor)

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass


class Blue(dbus.service.Object):
    connected = True

    @dbus.service.method("org.freedesktop.DBus.ObjectManager", out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        return {"/org/bluez/hci0/dev_AB_CD_EF_00_01_02": {
            "org.bluez.Device1": dict(Alias="Pad", Address=mac, Connected=self.connected),
            "org.bluez.Battery1": dict(Percentage=dbus.Byte(43))}}

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass


def supply(index, name=None, driver="logitech-hidpp-device", **updates):
    controller = name == ps
    hid = "0005:054C:0CE6" if controller else "0003:046D:4074"
    parent = root / "devices" / (hid + ".%04X" % index)
    path = parent / "power_supply" / (name or "hidpp_battery_" + str(index))
    path.mkdir(parents=True)
    binding = root / "bus/hid/drivers" / driver
    binding.mkdir(parents=True, exist_ok=True)
    (parent / "driver").symlink_to(binding)
    attrs = dict(type="Battery", scope="Device", model_name="Twin", status="Discharging",
                 serial_number="A1-B2-C3-%02X" % index, capacity=66, online=1)
    if controller:
        attrs = dict(type="Battery", scope="Device", present=1, status="Charging", capacity=75)
    attrs.update(updates)
    for key, value in attrs.items():
        if value is not None:
            (path / key).write_text(str(value) + "\n")
    (supplies / path.name).symlink_to(path)
    return path


def input_supply(index, vid, pid, level, model, serial, receiver=None, bluetooth=False,
                 interface="04", revision="0100", driver=None):
    logi = vid == "046d"
    usb = root / "devices" / str(index)
    parent = usb / "interface"
    parent.mkdir(parents=True)
    for k, v in dict(idVendor=vid, idProduct=receiver or pid, bcdDevice=revision, serial=serial).items():
        (usb / k).write_text(v)
    (parent / "bInterfaceNumber").write_text(interface)

    def bind(node, module):
        binding = root / "bus/hid/drivers" / module
        binding.mkdir(parents=True, exist_ok=True)
        (node / "driver").symlink_to(binding)

    if receiver:
        parent /= "0003:046D:" + receiver.upper() + ".0100"
        parent.mkdir()
        bind(parent, "logitech-djreceiver")
    prefix = "0005" if bluetooth else "0003"
    hid = parent / ("%s:%s:%s.%04X" % (prefix, vid.upper(), pid.upper(), index))
    name = "hidpp_battery_" + str(index) if logi else "keychron_mouse"
    path = hid / "power_supply" / name
    path.mkdir(parents=True)
    bind(hid, driver or ("logitech-hidpp-device" if logi else "keychron"))
    attrs = dict(model_name=model, type="Battery", scope="Device", capacity=level,
                 present=1, status="Charging")
    if logi:
        attrs.update(serial_number=serial, online=1)
    for k, v in attrs.items():
        (path / k).write_text(str(v))
    (supplies / name).symlink_to(path)
    return path


def pump(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        while context.iteration(False):
            pass
        time.sleep(.003)


def expect(*levels):
    end = time.monotonic() + 3
    while time.monotonic() < end:
        pump(.06)
        rows = {str(k): v for k, v in service.Get(api, "Devices", dbus_interface=props).items() if k != "fixture"}
        if sorted(v["Percent"] for v in rows.values()) == sorted(levels):
            return rows
    raise AssertionError((levels, rows))


up = Power(bus, "/org/freedesktop/UPower")
mouse = Peripheral(bus, "/org/freedesktop/UPower/devices/mouse")
blue = Blue(bus, "/")
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    supplies = root / "class/power_supply"
    supplies.mkdir(parents=True)
    supply(1, "BAT0", scope="System")
    supply(2, scope="System")
    supply(3, scope="Unknown")
    supply(4, type="UPS")
    supply(5, present=0)
    supply(6, online=0)
    supply(7, capacity=None, capacity_level="High")
    supply(8, capacity="40%")
    supply(9, capacity=101)
    supply(10, driver="hid-generic")
    supply(11, status="Unknown", capacity=100)
    supply(12, capacity=-1)
    supply(13, serial_number="")
    supply(14, "hid-fake-battery")
    supply(15, driver="playstation")
    supply(16, capacity=0)
    supply(17, capacity=100, status="Full")
    pad = supply(18, ps, "playstation")
    proc = subprocess.Popen([sys.argv[1]], stdout=subprocess.PIPE, env=dict(os.environ,
        BATTERY_TEST_SYSFS=tmp, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"],
        BATTERY_FIXTURE_STATE="absent"))
    try:
        assert proc.stdout.readline() == b"poll\n"
        service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
        rows = expect(0, 100, 75)
        gamepad = next(k for k in rows if k.startswith("bt:"))
        assert rows[gamepad]["Kind"] == "gamepad" and rows[gamepad]["Charge"] == "charging"
        assert any(v["Charge"] == "full" and v["Percent"] == 100 for v in rows.values())
        assert sum(k.startswith("hidpp:") for k in rows) == 2
        bus.request_name("org.bluez")
        assert expect(0, 100, 43)[gamepad]["Percent"] == 43
        blue.connected = False
        blue.PropertiesChanged("org.bluez.Device1", {"Connected": False}, [])
        expect(0, 100)
        bus.release_name("org.bluez")
        expect(0, 100, 75)
        (pad / "status").write_text("Unknown")
        device = supply(19, serial_number=serial)
        rows = expect(0, 100, 66)
        stable = next(k for k, v in rows.items() if v["Percent"] == 66)
        rev = service.Get(api, "SettingsJson", dbus_interface=props)
        assert serial not in rev and mac not in rev and tmp not in rev
        assert service.UpdateSettings(rev, stable, '{"name":"Desk"}', dbus_interface=api) == "ok"
        # The same driver placeholders must stay unavailable through UPower.
        mouse.native = pad.name
        bus.request_name(power)
        pump(.25)
        expect(0, 100, 66)
        mouse.native = "hidpp_battery_6"  # offline, unclassified HID++
        mouse.PropertiesChanged(power + ".Device", {}, [])
        pump(.25)
        expect(0, 100, 66)
        mouse.native = device.name
        mouse.PropertiesChanged(power + ".Device", {}, [])
        assert expect(0, 100, 34)[stable]["Kind"] == "mouse"
        mouse.native = "/sys/" + str(device.relative_to(root))
        mouse.level = 46.
        mouse.PropertiesChanged(power + ".Device", {}, [])
        assert expect(0, 100, 46)[stable]["Percent"] == 46
        mouse.native = ""
        mouse.level = 47.
        mouse.PropertiesChanged(power + ".Device", {}, [])
        assert expect(0, 100, 47)[stable]["Percent"] == 47
        mouse.level = -1.
        mouse.PropertiesChanged(power + ".Device", {}, [])
        expect(0, 100, 66)
        bus.release_name(power)
        duplicate = supply(20, serial_number=serial, capacity=55)
        expect(0, 100)
        (supplies / device.name).unlink()
        assert expect(0, 100, 55)[stable]["Percent"] == 55
        (supplies / duplicate.name).unlink()
        expect(0, 100)
        supply(21, serial_number=serial, capacity=51)
        assert expect(0, 100, 51)[stable]["Percent"] == 51
        data = json.loads(service.Get(api, "SettingsJson", dbus_interface=props))
        assert [d["name"] for d in data["devices"] if d["id"] == stable] == ["Desk"]
        # A pre-existing v1 path must remain selectable when a strong serial appears.
        mouse.vendor, mouse.serial, mouse.level = "", "", 27.
        bus.request_name(power)
        rows = expect(0, 100, 51, 27)
        legacy = next(k for k in rows if k.startswith("upower:"))
        rev = service.Get(api, "SettingsJson", dbus_interface=props)
        assert service.UpdateSettings(rev, legacy, '{"name":"Legacy"}', dbus_interface=api) == "ok"
        mouse.vendor, mouse.serial, mouse.level = "Logitech", "AA-BB-CC-EE", 28.
        mouse.PropertiesChanged(power + ".Device", {}, [])
        assert expect(0, 100, 51, 28)[legacy]["Percent"] == 28
        supply(22, serial_number=mouse.serial, capacity=82)
        pump(.2)
        bus.release_name(power)
        assert expect(0, 100, 51, 82)[legacy]["Percent"] == 82
        data = json.loads(service.Get(api, "SettingsJson", dbus_interface=props))
        assert [d["name"] for d in data["devices"] if d["id"] == legacy] == ["Legacy"]
        for link in supplies.iterdir():
            link.unlink()
        expect()
        rf = input_supply(30, "046d", "408e", 85, "Generic", serial, receiver="c539")
        input_supply(31, "046d", "408e", 87, "Generic", "AA-BB-CC-01", receiver="c539")
        input_supply(32, "046d", "4082", 64, "Generic", "AA-BB-CC-02", receiver="c52b")
        input_supply(33, "046d", "408a", 55, "Generic", "AA-BB-CC-03", receiver="ffff")
        input_supply(34, "046d", "b35b", 0, "Generic", mac, bluetooth=True)
        rows = expect(0, 55, 64, 85, 87)
        by_level = {v["Percent"]: v for v in rows.values()}
        assert by_level[0]["Transport"] == "bluetooth" and by_level[0]["Kind"] == "keyboard"
        assert by_level[55]["Kind"] == "device" and by_level[55]["Transport"] == "system"
        assert by_level[64]["Kind"] == "mouse" and by_level[64]["Name"] == "Logitech MX Master 3"
        assert rows[stable]["Transport"] == "wireless" and rows[stable]["Kind"] == "keyboard"
        assert by_level[87]["Name"] == by_level[85]["Name"] == "Logitech G915 TKL"
        cable = input_supply(35, "046d", "c343", 99, "Generic", serial)
        assert expect(0, 55, 64, 87, 99)[stable]["Transport"] == "usb"
        (supplies / cable.name).unlink()
        assert expect(0, 55, 64, 85, 87)[stable]["Transport"] == "wireless"
        mouse.native, mouse.level, mouse.serial = rf.name, 39., serial
        bus.request_name(power)
        assert expect(0, 39, 55, 64, 87)[stable]["Kind"] == "keyboard"
        bus.release_name(power)
        expect(0, 55, 64, 85, 87)
        for link in supplies.iterdir():
            link.unlink()
        expect()
        for index, (vid, pid, label) in enumerate([
                ("3434", "d028", "Keychron M5"), ("3434", "d048", "Keychron M5"),
                ("3434", "d049", "Keychron M6 8K"), ("3434", "d06d", "Keychron G4"),
                ("362d", "d028", "Lemokey G1"), ("362d", "d033", "Lemokey G1")], 40):
            path = input_supply(index, vid, pid, 100, label, "SYNTHETIC")
            rows = expect(100)
            uid, row = next(iter(rows.items()))
            assert row["Kind"] == "mouse" and row["Name"] == label and row["Charge"] == "charging"
            assert row["Transport"] == ("wireless" if pid == "d028" else "usb")
            assert "SYNTHETIC" not in uid and uid.startswith("usb:" + vid + ":" + pid)
            if index == 40:
                mouse.native, mouse.level, mouse.serial = path.name, 0., ""
                bus.request_name(power)
                assert expect(0)[uid]["Transport"] == "wireless"
                bus.release_name(power)
                expect(100)
            (supplies / path.name).unlink()
            expect()
        for index, options in enumerate([dict(interface="03"), dict(revision="zzz"),
                                         dict(driver="hid-generic"), dict(pid="ffff"),
                                         dict(model="Keychron Ultra-Link 8K"),
                                         dict(model="Lemokey G1"), dict(level=101)], 50):
            args = dict(vid="3434", pid="d028", level=80, model="Keychron M5", serial="unit")
            path = input_supply(index, **(args | options))
            pump(.16)
            expect()
            (supplies / path.name).unlink()
    finally:
        proc.terminate()
        assert proc.wait(timeout=4) == 0
