"""Fake both system services on a disposable bus. No hardware or system bus access."""
import json
import os
import subprocess
import sys
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

packaged = sys.argv[1] == "--packaged"
if packaged:
    # Never exercise the production provider with hardware visible.
    assert not os.path.exists("/sys/class/hidraw") and not os.path.exists("/sys/bus/usb")
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
blue = "org.bluez"
power = "org.freedesktop.UPower"
root = "/org/freedesktop/UPower"
props = "org.freedesktop.DBus.Properties"
manager = "org.freedesktop.DBus.ObjectManager"
mac = "AB:CD:EF:00:01:02"
context = GLib.MainContext.default()


server = "org.freedesktop.Notifications"
events = []


class Notifications(dbus.service.Object):
    @dbus.service.method(server, in_signature="susssasa{sv}i", out_signature="u")
    def Notify(self, app, replaces, icon, summary, body, actions, hints, timeout):
        assert app == "Battery Monitor" and hints["urgency"] in (1, 2)
        events.append((str(summary), str(body)))
        return len(events)


notifier = Notifications(bus, "/org/freedesktop/Notifications")
bus.request_name(server)


class Blue(dbus.service.Object):
    connected = True
    level = 64
    extra = {}

    @dbus.service.method(manager, out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        return {**self.extra, "/org/bluez/hci0/dev_AB_CD_EF_00_01_02": {
            blue + ".Device1": {"Alias": "Twin", "Connected": self.connected, "Address": mac,
                                "Icon": "input-mouse"},
            blue + ".Battery1": {"Percentage": dbus.Byte(self.level)}}}

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass


class Peripheral(dbus.service.Object):
    supersede = False
    fail = False
    reads = 0

    def __init__(self, i, **data):
        self.path = root + "/devices/synthetic" + str(i)
        self.values = dict(Type=dbus.UInt32(6), IsPresent=True, PowerSupply=False,
                           Model="Twin", Percentage=44.0, State=dbus.UInt32(1))
        self.values.update(data)
        super().__init__(bus, self.path)

    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        assert interface == power + ".Device"
        self.reads += 1
        if self.fail:
            raise dbus.exceptions.DBusException("Synthetic device unavailable")
        if self.supersede:
            self.supersede = False
            # The level changed again while this GetAll was outstanding.
            self.PropertiesChanged(power + ".Device", {"Percentage": self.values["Percentage"]}, [])
            return dict(self.values, Percentage=1.0)
        return self.values

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass


class Power(dbus.service.Object):
    scans = 0

    @dbus.service.method(power, out_signature="ao")
    def EnumerateDevices(self):
        self.scans += 1
        return [item.path for item in peripherals]

    @dbus.service.signal(power, signature="o")
    def DeviceRemoved(self, path):
        pass

    @dbus.service.signal(power, signature="o")
    def DeviceAdded(self, path):
        pass


def snapshot():
    raw = subprocess.check_output(["busctl", "--user", "--json=short", "get-property",
        "org.batterymonitor.Service1", "/org/batterymonitor/Monitor1",
        "org.batterymonitor.Monitor1", "Devices"])
    data = json.loads(raw)["data"]
    if packaged:
        return sorted(v["data"]["Percent"]["data"] for k, v in data.items() if not k.startswith("usb:"))
    assert "fixture" in data
    return sorted(v["data"]["Percent"]["data"] for k, v in data.items() if k != "fixture")


def expect(levels):
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        for _ in range(15):
            context.iteration(False)
            time.sleep(.005)
        result = snapshot()
        if result == levels:
            return
    raise AssertionError((levels, result))


adapter = Blue(bus, "/")
up = Power(bus, root)
peripherals = [Peripheral(0, Serial=mac, Percentage=80.0), Peripheral(1),
               Peripheral(2, Type=dbus.UInt32(2)), Peripheral(3, Type=dbus.UInt32(3)),
               Peripheral(4, PowerSupply=True), Peripheral(5, IsPresent=False),
               Peripheral(6, Percentage=101.0), Peripheral(7, BatteryLevel=dbus.UInt32(3))]
peripherals[-1].values.pop("Percentage")
peripherals.extend([Peripheral(8, Type=dbus.UInt32(999)), Peripheral(9, Percentage=float("nan")),
                    Peripheral(10, Percentage="0"), Peripheral(11, Type=dbus.UInt32(0))])
bus.request_name(blue)
bus.request_name(power)
env = dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
if not packaged:
    env["BATTERY_FIXTURE_STATE"] = "atk-cycle"
proc = subprocess.Popen(sys.argv[2:] if packaged else [sys.argv[1]], env=env, stdout=subprocess.PIPE)
try:
    if packaged:
        for _ in range(200):
            if bus.name_has_owner("org.batterymonitor.Service1"):
                break
            time.sleep(.01)
    else:
        assert proc.stdout.readline() == b"poll\n"
    expect([44, 64])
    service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
    api = "org.batterymonitor.Monitor1"

    def edit(key, **patch):
        before = service.Get(api, "SettingsJson", dbus_interface=props)
        assert service.UpdateSettings(before, key, json.dumps(patch), dbus_interface=api) == "ok"

    edit("", language="en")
    settings = json.loads(service.Get(api, "SettingsJson", dbus_interface=props))
    mouse = next(d["id"] for d in settings["devices"] if d["id"].startswith("bt:"))
    keyboard = next(d["id"] for d in settings["devices"] if d["id"].startswith("upower:"))
    edit(mouse, name="Desk", connected=True, disconnected=True)
    edit(keyboard, full=True, disconnected=True)
    if not packaged:
        edit("fixture", connected=True, disconnected=True, full=True, notifyLow=True, notifyCritical=True)
    assert not events

    def settle():
        for _ in range(40):
            context.iteration(False)
            time.sleep(.005)

    # A superseded reply must not generate a false critical alert.
    if not packaged:
        peripherals[1].supersede = True
        peripherals[1].PropertiesChanged(power + ".Device", {}, [])
        settle()
        settle()
        expect([44, 64])
        assert not any(body == "Twin" for _, body in events), events
    scans = up.scans
    old_reads = peripherals[1].reads
    peripherals[1].PropertiesChanged(power + ".Device", {"UpdateTime": dbus.UInt64(3)}, [])
    settle()
    assert peripherals[1].reads == old_reads
    assert up.scans == scans, "Unrelated property forced a full provider scan"

    def summaries():
        settle()
        return [title for title, body in events if body == "Desk"]

    def level(n):
        adapter.level = n
        adapter.PropertiesChanged(blue + ".Battery1", {"Percentage": dbus.Byte(n)}, [])
        expect([n, 44])

    for n in (15, 15, 16, 14, 5, 6, 5):
        level(n)
    assert summaries() == ["Low battery · 15%", "Critical battery · 5%"], events
    level(18)
    adapter.level = 0
    adapter.PropertiesChanged(blue + ".Battery1", {"Percentage": dbus.Byte(0)}, [])
    expect([0, 44])
    assert summaries()[-1] == "Critical battery · 0%"
    assert len(summaries()) == 3
    reads = [p.reads for p in peripherals]
    peripherals[1].values["Percentage"] = 100.0
    peripherals[1].PropertiesChanged(power + ".Device", {}, [])
    expect([0, 100])
    assert up.scans == scans and [p.reads - n for p, n in zip(peripherals, reads)] == [0, 1] + [0] * 10
    settle()
    assert not any(body == "Twin" for _, body in events)
    peripherals[1].values["State"] = dbus.UInt32(4)
    peripherals[1].PropertiesChanged(power + ".Device", {}, [])
    settle()
    peripherals[1].PropertiesChanged(power + ".Device", {}, [])
    settle()
    assert [e for e in events if e[1] == "Twin"] == [("Fully charged · 100%", "Twin")], events
    peripherals[1].values.update(Percentage=44.0, State=dbus.UInt32(2))
    peripherals[1].PropertiesChanged(power + ".Device", {}, [])
    adapter.connected = False
    adapter.PropertiesChanged(blue + ".Device1", {"Connected": False}, [])
    expect([44])
    assert summaries()[-1] == "Disconnected"
    peripherals[1].values["Percentage"] = 28.0
    peripherals[1].PropertiesChanged(power + ".Device", {}, ["Percentage"])
    expect([28])
    removed = peripherals.pop(1)
    up.DeviceRemoved(removed.path)
    expect([])
    settle()
    assert ("Disconnected", "Twin") in events
    peripherals.append(removed)
    up.DeviceAdded(removed.path)
    expect([28])
    bus.release_name(blue)
    expect([28, 80])
    bus.release_name(power)
    expect([])
    adapter.connected = True
    bus.request_name(blue)
    expect([0])
    settle()
    # No alerts for radio silence, expiry, wake, USB charging or return to wireless.
    # Only physical absence and the following valid sample may change connectivity.
    if not packaged:
        assert [e for e, body in events if body == "Synthetic"] == ["Disconnected", "Connected · 73%"], events
    assert sum(e.startswith("Connected") for e in summaries()) == 1
    edit("", language="pt_BR")
    for value in (50, 15, 5):
        adapter.level = value
        adapter.PropertiesChanged(blue + ".Battery1", {"Percentage": dbus.Byte(value)}, [])
        expect([value])
    assert summaries()[-2:] == ["Bateria baixa · 15%", "Bateria crítica · 5%"], events
    # An invalid BlueZ sample must yield to the same device via UPower.
    # A broken sibling must not suppress a valid device or trigger a disconnect.
    before = list(events)
    next(p for p in peripherals if p.path.endswith("synthetic11")).fail = True
    adapter.level = 255
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    peripherals[0].values.update(Serial="", NativePath="/org/bluez/hci0/dev_AB_CD_EF_00_01_02")
    bus.request_name(power)
    expect([28, 80])
    duplicate = Peripheral(12, Serial=mac, Percentage=42.0)
    peripherals.append(duplicate)
    up.DeviceAdded(duplicate.path)
    expect([28])
    peripherals.reverse()
    duplicate.PropertiesChanged(power + ".Device", {}, [])
    settle()
    expect([28])
    peripherals.remove(duplicate)
    up.DeviceRemoved(duplicate.path)
    # A BlueZ refresh while UPower is still resolving the remaining mirror
    # must not publish the duplicate's removal as a physical disconnection.
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([28, 80])
    adapter.level = 65
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([28, 65])
    settle()
    assert events == before, events
    bus.release_name(power)
    expect([65])
    bus.release_name(server)
    adapter.level = 50
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([50])
    adapter.level = 2
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([2])
    # Conflicting BlueZ objects must not depend on enumeration order.
    adapter.extra = {"/org/bluez/hci1/dev_AB_CD_EF_00_01_02": {
        blue + ".Device1": {"Connected": True, "Address": mac},
        blue + ".Battery1": {"Percentage": dbus.Byte(33)}}}
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([])
    adapter.extra.clear()
    adapter.PropertiesChanged(blue + ".Battery1", {}, [])
    expect([2])
    peripherals.extend([Peripheral(13, PowerSupply="false"), Peripheral(14, Type="5"),
                        Peripheral(15, IsPresent="true"), Peripheral(16, BatteryLevel="1"),
                        Peripheral(17, Serial="00:01:02:03:04:05",
                                   NativePath="/org/bluez/hci0/dev_A1_A2_A3_A4_A5_A6")])
    bus.request_name(power)
    expect([2, 28])
    assert proc.poll() is None
finally:
    if packaged and proc.poll() is None and bus.name_has_owner("org.batterymonitor.Service1"):
        bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1").StopMonitoring(dbus_interface=api)
    else:
        proc.terminate()
    assert proc.wait(timeout=3) == 0
