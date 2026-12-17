"""Private BlueZ, podsd and UPower alongside a timing-out native provider."""
import json
import os
from pathlib import Path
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
pods = "io.github.madeitdisfar.Podsd"
root = "/io/github/madeitdisfar/Podsd"
manager = "org.freedesktop.DBus.ObjectManager"
props = "org.freedesktop.DBus.Properties"
mac = "AA:BB:CC:DD:EE:FF"
path = "/dev_" + mac.replace(":", "_")
events = []
alerts = "org.freedesktop.Notifications"


class Recorder(dbus.service.Object):
    @dbus.service.method(alerts, in_signature="susssasa{sv}i", out_signature="u")
    def Notify(self, app, replaces, icon, title, body, actions, hints, timeout):
        events.append((str(title), str(body)))
        return len(events)


class Blue(dbus.service.Object):
    connected = True
    level = 42

    @dbus.service.method(manager, out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        return {"/org/bluez/hci0" + path: {
            "org.bluez.Device1": dict(Connected=self.connected, Address=mac, Alias="Pods"),
            "org.bluez.Battery1": dict(Percentage=dbus.Byte(self.level))}}

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, changed, invalid):
        pass


power = "org.freedesktop.UPower"
power_root = "/org/freedesktop/UPower"


class Power(dbus.service.Object):
    @dbus.service.method(power, out_signature="ao")
    def EnumerateDevices(self):
        return [power_root + "/devices/" + key for key in ("buds", "keyboard")]


class Supply(dbus.service.Object):
    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        buds = self.__dbus_object_path__.endswith("/buds")
        return dict(Type=dbus.UInt32(17 if buds else 6), IsPresent=True, PowerSupply=False,
                    Model="Pods", Serial=mac if buds else "", Percentage=39.0 if buds else 76.0)


class Pods(dbus.service.Object):
    scans = 0
    values = dict(Connected=True, Ready=True, Address=mac, Model="A3064", Name="Pods",
                  BatterySource="aacp", BatteryLeft=70, BatteryRight=0, BatteryCase=90,
                  ChargingLeft=False, ChargingRight=True, ChargingCase=True,
                  BatteryCaseLive=True, BatteryCaseTime=dbus.Int64(time.time()))

    @dbus.service.method(manager, out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        self.scans += 1
        return {root + path: {pods + ".Device1": self.values}}


class Part(dbus.service.Object):
    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, changed, invalid):
        pass

    def update(self, **values):
        server.values.update(values)
        self.PropertiesChanged(pods + ".Device1", values, [])


def pump(duration=.2):
    until = time.monotonic() + duration
    while time.monotonic() < until:
        context.iteration(False)
        time.sleep(.003)


def rows():
    return {str(k): v for k, v in service.Get("org.batterymonitor.Monitor1", "Devices",
            dbus_interface=props).items() if k.startswith("bt:")}


def expect(*parts):
    until = time.monotonic() + 3
    while time.monotonic() < until:
        pump(.06)
        result = rows()
        if set(result) == {parent + "/" + p for p in parts}:
            return {k.split("/")[-1]: v for k, v in result.items()}
    raise AssertionError((parts, result))


blue = Blue(bus, "/")
server = Pods(bus, root)
part = Part(bus, root + path)
recorder = Recorder(bus, "/org/freedesktop/Notifications")
bus.request_name(alerts)
bus.request_name("org.bluez")
packaged = sys.argv[1] == "--packaged"
env = dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
if packaged:
    assert not Path("/sys/bus/usb").exists() and not list(Path("/dev").glob("hidraw*"))
else:
    env["BATTERY_FIXTURE_STATE"] = "timeout"
proc = subprocess.Popen(sys.argv[2:] if packaged else [sys.argv[1]], env=env, stdout=subprocess.PIPE)
try:
    if packaged:
        for _ in range(300):
            if bus.name_has_owner("org.batterymonitor.Service1"):
                break
            time.sleep(.01)
    else:
        assert proc.stdout.readline() == b"poll\n"
    service = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
    pump()
    parent, = rows()
    assert rows()[parent]["Percent"] == 42 and not server.scans
    bus.request_name(pods)
    data = expect("left", "right", "case")
    assert all(v["ParentId"] == parent and v["Component"] == k for k, v in data.items())
    assert data["right"]["Percent"] == 0 and data["right"]["Charge"] == "charging"
    assert data["left"]["Percent"] == 70 and data["left"]["Charge"] == "not_charging"
    assert data["case"]["Percent"] == 90 and data["case"]["Charge"] == "charging"
    diagnostic = Path(__file__).resolve().parents[1] / "tools/identify-airpods.py"
    with subprocess.Popen([sys.executable, diagnostic], stdout=subprocess.PIPE,
                          env=dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])) as probe:
        while probe.poll() is None:
            pump(.01)
        output = probe.stdout.read().decode()
        assert probe.returncode == 0 and mac not in output and path not in output and "Pods" not in output
        report = json.loads(output)
        assert report["bluez"][0]["id"] == report["podsd"][0]["id"] == 1
        assert report["podsd"][0]["BatteryRight"] == 0 and report["upower"] == "inactive"
    # Same label on an unrelated keyboard, plus a scalar mirror of the pair.
    up = Power(bus, power_root)
    supplies = [Supply(bus, power_root + "/devices/" + key) for key in ("buds", "keyboard")]
    bus.request_name(power)
    pump(.65)
    all_rows = service.Get("org.batterymonitor.Monitor1", "Devices", dbus_interface=props)
    if packaged:
        assert len([key for key in all_rows if not key.startswith("usb:")]) == 4
    else:
        assert len(all_rows) == 5 and all_rows["fixture"]["Fault"] == "timeout"
    assert parent not in all_rows and len(rows()) == 3
    keyboard, = [key for key in all_rows if key.startswith("upower:")]
    assert all_rows[keyboard]["Kind"] == "keyboard" and all_rows[keyboard]["Percent"] == 76
    part.update(BatteryLeft=-1, ChargingRight="false", BatteryCaseLive=False,
                BatteryCaseTime=dbus.Int64(time.time() - 58))
    data = expect("right", "case")
    assert data["right"]["Charge"] == "unknown"
    case = data["case"]
    assert case["Availability"] == "stale" and case["LastPercent"] == 90
    assert "Percent" not in case and case["Charge"] == "unknown" and "LastValidMs" in case
    expect("right")
    part.update(BatteryLeft=1, BatteryRight=101, BatteryCaseTime=dbus.Int64(time.time()+60))
    expect("left")
    pump()
    assert not events
    part.update(BatteryLeft=80)
    pump()
    part.update(BatteryLeft=10)
    pump()
    assert len(events) == 1 and "10%" in events[0][0], events
    part.update(BatteryLeft=10)
    pump()
    assert len(events) == 1
    for field, invalid in (("Ready", False), ("Connected", False), ("BatterySource", "ble"),
                           ("Address", "11:22:33:44:55:66"), ("BatteryLeft", "10")):
        old = server.values[field]
        part.update(**{field: invalid})
        pump()
        assert list(rows()) == [parent], rows()
        part.update(**{field: old})
        expect("left")
    blue.connected = False
    blue.PropertiesChanged("org.bluez.Device1", {"Connected": False}, [])
    expect()
    scans = server.scans
    part.update(BatteryLeft=9)
    pump()
    assert server.scans == scans
    blue.connected = True
    blue.level = 255
    blue.PropertiesChanged("org.bluez.Device1", {"Connected": True}, [])
    assert expect("left")["left"]["Percent"] == 9
    bus.release_name(pods)
    pump()
    assert rows()[parent]["Percent"] == 39  # Invalid BlueZ level, UPower fallback.
    bus.release_name(power)
    expect()
    bus.request_name(pods)
    expect("left")
    bus.release_name("org.bluez")
    expect()
    assert len(events) == 1, events
finally:
    if packaged and bus.name_has_owner("org.batterymonitor.Service1"):
        bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1").StopMonitoring(
            dbus_interface="org.batterymonitor.Monitor1")
    else:
        proc.terminate()
    assert proc.wait(timeout=3) == 0
