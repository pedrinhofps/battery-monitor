"""Run with dbus-run-session -- python3 tools/bench-system.py BUILD/service-fixture.

--mixed adds the generic cache/daemon run. --inputs runs only the classified
HID++ and OpenRazer workload, also usable with the pre-classification fixture.
"""
import os
from pathlib import Path
import subprocess
import sys
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

fixture = Path(sys.argv[1]).resolve()
inputs = "--inputs" in sys.argv[2:]
if fixture.name != "service-fixture" or not os.environ.get("DBUS_SESSION_BUS_ADDRESS"):
    raise SystemExit("Requires service-fixture and a disposable session")
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
power = "org.freedesktop.UPower"
root = "/org/freedesktop/UPower"
props = "org.freedesktop.DBus.Properties"
context = GLib.MainContext.default()


class Manager(dbus.service.Object):
    scans = 0
    reads = 0

    @dbus.service.method(power, out_signature="ao")
    def EnumerateDevices(self):
        self.scans += 1
        return [p.path for p in devices]


class Device(dbus.service.Object):
    level = 40

    def __init__(self, index):
        self.path = root + "/devices/mouse_" + str(index)
        super().__init__(bus, self.path)

    @dbus.service.method(props, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        manager.reads += 1
        return dict(Type=dbus.UInt32(5), Model="Mouse", IsPresent=True, PowerSupply=False,
                    Percentage=float(self.level), BatteryLevel=dbus.UInt32(1))

    @dbus.service.signal(props, signature="sa{sv}as")
    def PropertiesChanged(self, interface, data, invalid):
        pass


def pump(seconds):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        while context.iteration(False):
            pass
        time.sleep(.001)


def sample(pid):
    proc = Path("/proc", str(pid))
    tasks = list((proc / "task").iterdir())
    cpu = sum(int((t / "schedstat").read_text().split()[0]) for t in tasks)
    mem = {line.split(":")[0]: int(line.split()[1]) for line in
           (proc / "smaps_rollup").read_text().splitlines()[1:]}
    return cpu, mem["Pss"], mem["Rss"], len(tasks)


if bus.name_has_owner(power) or bus.name_has_owner("org.batterymonitor.Service1"):
    raise SystemExit("Use a fresh private bus")
manager = Manager(bus, root)
devices = [Device(i) for i in range(12)]
env = dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"],
           BATTERY_FIXTURE_STATE="absent")
print("devices,seconds,cpu_ms,pss_KiB,rss_KiB,threads,enumerations,get_all")
for count in (() if inputs else (0, len(devices))):
    if count:
        bus.request_name(power)
    for run in range(3):
        manager.scans = manager.reads = 0
        proc = subprocess.Popen([fixture], env=env, stdout=subprocess.DEVNULL)
        try:
            pump(.45)
            start = sample(proc.pid)[0]
            before = time.monotonic()
            for i in range(20):
                if count:
                    devices[0].level = 41 + i
                    devices[0].PropertiesChanged(power + ".Device", {"Percentage": 41.0 + i}, [])
                pump(.13)
            cpu, pss, rss, threads = sample(proc.pid)
            elapsed = time.monotonic() - before
            monitor = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
            data = monitor.Get("org.batterymonitor.Monitor1", "Devices", dbus_interface=props)
            assert len(data) == count + 1 and (not count or any(d.get("Percent") == 60 for d in data.values()))
            print(count, round(elapsed, 3), round((cpu-start)/1e6, 3), pss, rss, threads,
                  manager.scans, manager.reads, sep=",", flush=True)
        finally:
            proc.terminate()
            assert proc.wait(timeout=4) == 0

# Optional additional cost of a real 10 s refresh with simulated cached supplies
# and a running session owner. This phase requires the new adapters.
if inputs or "--mixed" in sys.argv[2:]:
    import tempfile

    class RazerManager(dbus.service.Object):
        @dbus.service.method("razer.devices", out_signature="as")
        def getDevices(self):
            return ["DEMO123"]

    class Mouse(dbus.service.Object):
        reads = 0

        @dbus.service.method("razer.device.misc", out_signature="s")
        def getDeviceType(self):
            return "mouse"

        @dbus.service.method("razer.device.misc", out_signature="s")
        def getDeviceName(self):
            return "Demo"

        @dbus.service.method("razer.device.power", out_signature="d")
        def getBattery(self):
            self.reads += 1
            return 72.

    class Viper(Mouse):
        lookups = 0

        @dbus.service.method("razer.device.misc", out_signature="ai")
        def getVidPid(self):
            self.lookups += 1
            return [0x1532, 0x007b]

    if not inputs:
        bus.release_name(power)
    bus.request_name("org.razer")
    razer = RazerManager(bus, "/org/razer")
    mouse = (Viper if inputs else Mouse)(bus, "/org/razer/device/DEMO123")
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        driver = base / "bus/hid/drivers/logitech-hidpp-device"
        driver.mkdir(parents=True)
        supplies = base / "class/power_supply"
        supplies.mkdir(parents=True)
        parent = base / "devices"
        if inputs:
            receiver = parent / "interface" / "0003:046D:C52B.0001"
            receiver.mkdir(parents=True)
            (parent / "idVendor").write_text("046d")
            (parent / "idProduct").write_text("c52b")
            binding = driver.parent / "logitech-djreceiver"
            binding.mkdir()
            (receiver / "driver").symlink_to(binding)
            parent = receiver
        for i in range(4):
            product = ("405B", "4066", "408A", "4082")[i] if inputs else "4074"
            hid = parent / ("0003:046D:%s.%04X" % (product, i))
            supply = hid / "power_supply" / ("hidpp_battery_%d" % i)
            supply.mkdir(parents=True)
            (hid / "driver").symlink_to(driver)
            (supplies / supply.name).symlink_to(supply)
            for key, value in dict(type="Battery", scope="Device", capacity=31+i, online=1,
                                   status="Discharging", serial_number="AA-BB-CC-0%d" % i).items():
                (supply / key).write_text(str(value))
        proc = subprocess.Popen([fixture], env=dict(env, BATTERY_TEST_SYSFS=tmp), stdout=subprocess.DEVNULL)
        try:
            pump(.6)
            start = sample(proc.pid)[0]
            before = time.monotonic()
            (supply / "capacity").write_text("55")
            pump(10.5)
            cpu, pss, rss, threads = sample(proc.pid)
            elapsed = time.monotonic() - before
            monitor = bus.get_object("org.batterymonitor.Service1", "/org/batterymonitor/Monitor1")
            data = monitor.Get("org.batterymonitor.Monitor1", "Devices", dbus_interface=props)
            assert sorted(d["Percent"] for k, d in data.items() if k != "fixture") == [31, 32, 33, 55, 72]
            assert mouse.reads == 2
            if inputs:
                rows = [v for k, v in data.items() if k != "fixture"]
                classified = sum(v["Transport"] == "wireless" for v in rows)
                assert (classified, mouse.lookups) in ((0, 0), (5, 1))
                print(f"classified={classified} getVidPid={mouse.lookups} getBattery={mouse.reads}", file=sys.stderr)
            print(5, round(elapsed, 3), round((cpu-start)/1e6, 3), pss, rss, threads, 0, 0, sep=",")
        finally:
            proc.terminate()
            assert proc.wait(timeout=4) == 0
