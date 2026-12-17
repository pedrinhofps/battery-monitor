"""Isolated UPower, native fixture, notifications and synthetic headset power supplies."""
import os
from pathlib import Path
import select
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
notifications = "org.freedesktop.Notifications"
events = []


class Mock(dbus.service.Object):
    @dbus.service.method(power, out_signature="ao")
    def EnumerateDevices(self):
        return ["/org/freedesktop/UPower/devices/headset"]

    @dbus.service.method(notifications, in_signature="susssasa{sv}i", out_signature="u")
    def Notify(self, app, replaces, icon, summary, body, actions, hints, timeout):
        events.append((str(summary), str(body)))
        return len(events)


class Device(dbus.service.Object):
    level, age, state, kind = 53., 0, 0, 17

    @dbus.service.method(props, in_signature="ss", out_signature="v")
    def Get(self, interface, key):
        return self.GetAll(interface)[key]

    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        return dict(Type=dbus.UInt32(self.kind), IsPresent=True, PowerSupply=False, Model="Twin",
                    NativePath=self.native, Percentage=self.level, State=dbus.UInt32(self.state),
                    UpdateTime=dbus.UInt64(int(time.time()) - self.age))

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass

    def update(self, native, level, age=0, state=0):
        self.native, self.level, self.age, self.state = native, float(level), age, state
        self.PropertiesChanged(power + ".Device", {}, [])


def pump(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        while context.iteration(False):
            pass
        time.sleep(.003)


def expect(*levels):
    end = time.monotonic() + 3
    while time.monotonic() < end:
        pump(.05)
        rows = service.Get(api, "Devices", dbus_interface=props)
        if sorted(v.get("Percent", -1) for v in rows.values()) == sorted(levels):
            assert all(v["Kind"] == ("mouse" if mouse_case else "headset") and v["Transport"] == "wireless"
                       and v["Experimental"] for v in rows.values())
            return rows
    raise AssertionError((levels, rows))


def supply(index, pid, value, status="Discharging", serial=None, driver=None):
    steel = pid.startswith(("12", "22"))
    vid = "3554" if pid == "f508" else "03f0" if pid == "018b" else "1038" if steel else "1b1c"
    usb = root / "devices" / str(index)
    interface = usb / "intf"
    hid = interface / ("0003:%s:%s.%04X" % (vid.upper(), pid.upper(), index))
    name = ("steelseries_headset_battery_" + str(index) if steel else
            "corsair-void-%d-battery" % index if vid == "1b1c" else "other-battery")
    path = hid / "power_supply" / name
    path.mkdir(parents=True)
    for attr, text in dict(idVendor=vid, idProduct=pid, serial=serial or "unit-%d" % index,
                           bcdDevice="0102").items():
        (usb / attr).write_text(text + "\n")
    (interface / "bInterfaceNumber").write_text("01" if pid == "f508" else "03")
    binding = root / "bus/hid/drivers" / (driver or ("hid-steelseries-arctis" if steel else "hid-corsair-void"))
    binding.mkdir(parents=True, exist_ok=True)
    (hid / "driver").symlink_to(binding)
    for attr, text in dict(type="Battery", scope="Device", capacity=value, status=status, present=1).items():
        (path / attr).write_text(str(text))
    (supplies / name).symlink_to(path)
    return path


manager = Mock(bus, "/org/freedesktop/UPower")
notifier = Mock(bus, "/org/freedesktop/Notifications")
device = Device(bus, "/org/freedesktop/UPower/devices/headset")
bus.request_name(notifications)
mouse_case = "--mouse" in sys.argv
if mouse_case:
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        supplies = root / "class/power_supply"
        supplies.mkdir(parents=True)
        native = supply(1, "f508", 53, serial="native-unit", driver="hid-generic")
        hid = native.parent.parent
        (hid / "hidraw/hidraw1").mkdir(parents=True)
        (hid / "report_descriptor").write_bytes(bytes.fromhex(
            "06 02 ff 09 02 a1 01 85 08 95 10 75 08 91 02 81 02 c0"))
        device.native, device.kind = native.name, 5
        proc = subprocess.Popen([sys.argv[1]], stdout=subprocess.PIPE, env=dict(os.environ,
            BATTERY_TEST_SYSFS=tmp, BATTERY_FIXTURE_MOUSE=str(hid),
            DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"]))
        try:
            assert proc.stdout.readline() == b"native\n"
            service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
            uid = next(iter(expect(79)))
            bus.request_name(power)
            assert expect(53)[uid]["Charge"] == "unknown"
            pump(.56)
            assert not select.select([proc.stdout], [], [], 0)[0], "Redundant mouse query"
            device.update(native.name, 0, state=1)
            assert expect(0)[uid]["Charge"] == "charging"
            device.update(native.name, 100, state=4)
            assert expect(100)[uid]["Charge"] == "full"
            device.update(native.name, 4, age=15)
            expect(79)
            pump(.15)
            assert len(events) == 1 and "0%" in events[0][0], events
            # A fresh timestamp alone can make the same cached level usable again.
            device.age = 0
            device.PropertiesChanged(power + ".Device", {"UpdateTime": dbus.UInt64(time.time())}, [])
            assert expect(4)[uid]["Charge"] == "unknown"
            pump(.15)
            assert len(events) == 2 and "4%" in events[-1][0], events
            device.update(native.name, 82)
            expect(82)  # Rearm before the gap and subsequent low-level recovery.
            # A driver-owned export must reach UPower instead of being swallowed as a native mirror.
            (hid / "driver").unlink()
            (hid / "driver").symlink_to(root / "bus/hid/drivers/pulsar")
            (root / "bus/hid/drivers/pulsar").mkdir()
            device.update(native.name, 66)
            # Allow the absent publication and the next scan's eviction.
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                pump(.05)
                rows = service.Get(api, "Devices", dbus_interface=props)
                if uid not in rows and len(rows) == 1:
                    break
            assert len(rows) == 1 and uid not in rows
            assert next(iter(rows)).startswith("upower:") and next(iter(rows.values()))["Percent"] == 66
            (hid / "driver").unlink()
            (hid / "driver").symlink_to(root / "bus/hid/drivers/hid-generic")
            device.update(native.name, 4)
            assert expect(4)[uid]["Charge"] == "unknown"
            pump(.15)
            assert len(events) == 2, events  # No threshold alert across the gap.
        finally:
            proc.terminate()
            assert proc.wait(timeout=4) == 0
    sys.exit(0)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    supplies = root / "class/power_supply"
    supplies.mkdir(parents=True)
    native = supply(1, "018b", 53, serial="native-unit", driver="hid-generic")
    hid = native.parent.parent
    (hid / "hidraw/hidraw1").mkdir(parents=True)
    (hid / "report_descriptor").write_bytes(bytes.fromhex(
        "06 90 ff 0a 03 03 a1 01 85 06 75 08 95 13 81 02 95 33 91 02 c0"))
    void = supply(2, "0a51", 86, "Charging")
    supply(3, "0a51", 0)
    supply(4, "12b6", 46)
    supply(5, "227e", 100, "Full")
    discrete = supply(6, "2202", 75)
    offline = supply(7, "22a1", 100, "Unknown")
    supply(8, "0a55", 88, driver="hid-generic")
    supply(9, "0a55", 101)
    supply(10, "0a55", 42, serial="collision")
    supply(11, "0a55", 41, serial="collision")
    proc = subprocess.Popen([sys.argv[1]], stdout=subprocess.PIPE, env=dict(os.environ,
        BATTERY_TEST_SYSFS=tmp, BATTERY_FIXTURE_HEADSET=str(hid),
        DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"]))
    try:
        assert proc.stdout.readline() == b"native\n"
        service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
        levels = [0, 46, 86, 100]
        rows = expect(*levels, 79)
        ids = {v["Percent"]: k for k, v in rows.items()}
        assert rows[ids[46]]["Charge"] == "unknown"
        assert rows[ids[100]]["Charge"] == "full"
        assert rows[ids[86]]["Charge"] == "charging"
        rev = service.Get(api, "SettingsJson", dbus_interface=props)
        assert tmp not in rev and "native-unit" not in rev
        assert service.UpdateSettings(rev, ids[86], '{"name":"Studio"}', dbus_interface=api) == "ok"
        device.native = native.name
        bus.request_name(power)
        assert expect(*levels, 53)[ids[79]]["Charge"] == "unknown"
        pump(.56)
        assert not select.select([proc.stdout], [], [], 0)[0], "Redundant native query"
        device.update(native.name, 100, state=4)
        assert expect(*levels, 100)[ids[79]]["Charge"] == "full"
        device.update(native.name, 20, age=15)
        expect(*levels, 79)
        device.update(void.name, 62, state=2)
        assert expect(0, 46, 62, 79, 100)[ids[86]]["Charge"] == "not_charging"
        device.update(discrete.name, 75)
        expect(*levels, 79)
        device.update(offline.name, 100)
        pump(.2)
        expect(*levels, 79)
        bus.release_name(power)
        (supplies / void.name).unlink()
        expect(0, 46, 79, 100)
        supply(12, "0a51", 4, serial="unit-2")
        assert expect(0, 4, 46, 79, 100)[ids[86]]["Percent"] == 4
        pump(.12)
        assert not events, events
        # A real crossing on uninterrupted samples must still alert.
        device.update(native.name, 12)
        bus.request_name(power)
        expect(0, 4, 12, 46, 100)
        pump(.15)
        assert len(events) == 1 and "12%" in events[0][0], events
        assert "Studio" in service.Get(api, "SettingsJson", dbus_interface=props)
    finally:
        proc.terminate()
        assert proc.wait(timeout=4) == 0
