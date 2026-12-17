"""Private session with OpenRazer-shaped objects and competing UPower data."""
import json
import os
import subprocess
import sys
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
context = GLib.MainContext.default()
name = "org.razer"
root = "/org/razer"
misc = "razer.device.misc"
power = "razer.device.power"
upower = "org.freedesktop.UPower"
props = "org.freedesktop.DBus.Properties"
api = "org.batterymonitor.Monitor1"


class Manager(dbus.service.Object):
    scans = 0

    @dbus.service.method("razer.devices", out_signature="as")
    def getDevices(self):
        self.scans += 1
        return serials

    @dbus.service.signal("razer.devices")
    def device_added(self):
        pass

    @dbus.service.signal("razer.devices")
    def device_removed(self):
        pass


class Device(dbus.service.Object):
    reads = 0
    metadata = 0
    charges = 0

    def __init__(self, serial, value):
        self.value = value
        super().__init__(bus, root + "/device/" + serial)

    @dbus.service.method(misc, out_signature="s")
    def getDeviceName(self):
        self.metadata += 1
        return "Razer Twin"

    @dbus.service.method(misc, out_signature="s")
    def getDeviceType(self):
        return "mouse"


class Level(Device):
    @dbus.service.method(power, out_signature="d")
    def getBattery(self):
        self.reads += 1
        if self.value is None:
            raise dbus.DBusException("unavailable")
        return self.value


class Mouse(Level):
    @dbus.service.method(power, out_signature="b")
    def isCharging(self):
        self.charges += 1
        return True


class Profile(Mouse):
    kind = "keyboard"
    ids = [0x1532, 0x0271]

    @dbus.service.method(misc, out_signature="s")
    def getDeviceType(self):
        return self.kind

    @dbus.service.method(misc, out_signature="ai")
    def getVidPid(self):
        return self.ids


class Delayed(Device):
    reply = None

    @dbus.service.method(power, out_signature="d", async_callbacks=("success", "error"))
    def getBattery(self, success, error):
        self.reply = success


class UPower(dbus.service.Object):
    @dbus.service.method(upower, out_signature="ao")
    def EnumerateDevices(self):
        return ["/org/freedesktop/UPower/devices/mouse"]


class Mirror(dbus.service.Object):
    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        return dict(Vendor="Razer", Model="Twin", Serial="GOOD123", Percentage=33.0,
                    PowerSupply=False, IsPresent=True, Type=dbus.UInt32(5))


def pump(seconds=.15):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        while context.iteration(False):
            pass
        time.sleep(.003)


def expect(*levels, timeout=3):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        pump(.05)
        rows = {str(k): v for k, v in service.Get(api, "Devices", dbus_interface=props).items() if k != "fixture"}
        if sorted(v["Percent"] for v in rows.values()) == sorted(levels):
            return rows
    raise AssertionError((levels, rows))


manager = Manager(bus, root)
up = UPower(bus, "/org/freedesktop/UPower")
mirror = Mirror(bus, "/org/freedesktop/UPower/devices/mouse")
good = Mouse("GOOD123", 50.6)
second = Level("OTHER", 0.)
plain = Device("PLAIN", 77.)
slow = Delayed("SLOW", None)
bad = [Mouse("BAD" + str(i), v) for i, v in enumerate([-1., 101., float("nan"), None])]
serials = ["GOOD123", "OTHER", "PLAIN", "UNKNOWN_15320000_0000", "bad/path"] + [
    "BAD" + str(i) for i in range(len(bad))]
proc = subprocess.Popen([sys.argv[1]], stdout=subprocess.PIPE, env=dict(os.environ,
    BATTERY_FIXTURE_STATE="absent", DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"]))
try:
    assert proc.stdout.readline() == b"poll\n"
    service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
    expect()
    assert manager.scans == 0
    bus.request_name(name)
    rows = expect(0, 51)
    first = next(k for k in rows if rows[k]["Percent"] == 51)
    assert first.startswith("razer:") and "GOOD123" not in first
    assert rows[first]["Charge"] == "charging" and rows[first]["Kind"] == "mouse"
    assert next(v for v in rows.values() if not v["Percent"])["Charge"] == "unknown"
    rev = service.Get(api, "SettingsJson", dbus_interface=props)
    assert "GOOD123" not in rev and service.UpdateSettings(rev, first, '{"name":"Desk"}', dbus_interface=api) == "ok"
    pump()
    assert not plain.metadata and all(d.reads == 1 and not d.charges for d in bad)
    assert good.reads == good.charges == 1 and manager.scans == 1
    bus.request_name(upower)
    assert expect(0, 33)[first]["Percent"] == 33
    second.value = 87.
    expect(33, 87, timeout=12)
    assert good.reads == 1 and second.reads == 2 and manager.scans == 1
    bus.release_name(upower)
    expect(51, 87)
    serials.remove("OTHER")
    manager.device_removed()
    expect(51)
    serials.append("GOOD123")
    manager.device_added()
    expect()
    serials.remove("GOOD123")
    manager.device_removed()
    expect(51)
    serials.append("SLOW")
    manager.device_added()
    pump(.35)
    assert slow.reply is not None
    bus.release_name(name)
    expect()
    serials.remove("SLOW")
    good.value = 72.
    bus.request_name(name)
    assert expect(72)[first]["Percent"] == 72
    slow.reply(99.)
    pump()
    expect(72)
    kb = Profile("KEY1", 100.)
    twin = Profile("KEY2", 0.)
    serials.extend(["KEY1", "KEY2"])
    manager.device_added()
    rows = expect(72, 100, 0)
    keys = [k for k, row in rows.items() if row["Kind"] == "keyboard"]
    assert len(keys) == 2 and all(rows[k]["Transport"] == "wireless" and
        rows[k]["Name"] == "Razer BlackWidow V3 Mini HyperSpeed" for k in keys)
    keyboard = next(k for k in keys if rows[k]["Percent"] == 100)
    rev = service.Get(api, "SettingsJson", dbus_interface=props)
    assert service.UpdateSettings(rev, keyboard, '{"name":"Keys"}', dbus_interface=api) == "ok"
    # Both topology signals can coalesce while the daemon keeps the same path.
    kb.ids, kb.value = [0x1532, 0x0258], 67.
    manager.device_removed()
    manager.device_added()
    rows = expect(72, 67, 0)
    assert rows[keyboard]["Transport"] == "usb" and twin.reads == 1
    kb.ids, kb.value = [0x1532, 0x0271], 21.
    manager.device_added()
    assert expect(72, 21, 0)[keyboard]["Transport"] == "wireless"
    for ids in ([0x1532], [0x1234, 0x0271], [0x1532, 0x007b], [0x1532, 0xffff]):
        kb.ids = ids
        manager.device_added()
        pump(.25)
        row = expect(72, 21, 0)[keyboard]
        assert row["Transport"] == "system" and row["Name"] == "Razer Twin"
    kb.kind, kb.ids, kb.value = "mouse", [0x1532, 0x007b], 41.
    manager.device_added()
    row = expect(72, 41, 0)[keyboard]
    assert row["Transport"] == "wireless" and row["Name"] == "Razer Viper Ultimate"
    devices = json.loads(service.Get(api, "SettingsJson", dbus_interface=props))["devices"]
    assert [d["name"] for d in devices if d["id"] == keyboard] == ["Keys"]
    assert [d["name"] for d in devices if d["id"] == first] == ["Desk"]
    # A rapid replug can reuse the same owner, serial, path and metadata.
    slow.reply = None
    serials.append("SLOW")
    manager.device_added()
    pump(.35)
    assert slow.reply is not None
    pending = slow.reply
    manager.device_removed()
    manager.device_added()
    pump(.25)
    pending(99.)
    pump()
    expect(72, 41, 0)
finally:
    proc.terminate()
    assert proc.wait(timeout=4) == 0
