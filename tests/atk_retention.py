"""Exercise the real settings and D-Bus boundary with an accelerated, simulated ATK."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import dbus

bus = dbus.SessionBus()
name = "org.batterymonitor.Service1"
interface = "org.batterymonitor.Monitor1"
device = "usb:373b:12cc:0503:01"


def wait(predicate):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(.01)
    raise AssertionError("Missing service transition")


def settings():
    return monitor.Get(interface, "SettingsJson", dbus_interface="org.freedesktop.DBus.Properties")


def sample():
    return monitor.Get(interface, "Devices", dbus_interface="org.freedesktop.DBus.Properties")[device]


def toggle(enabled):
    assert monitor.UpdateSettings(settings(), device, json.dumps({"keepLast": enabled}),
                                  dbus_interface=interface) == "ok"


with tempfile.TemporaryDirectory() as home:
    for mode in ("atk-retain", "atk-restart"):
        env = dict(os.environ, BATTERY_TEST_HOME=home, BATTERY_FIXTURE_STATE=mode,
                   DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
        proc = subprocess.Popen([sys.argv[1]], env=env)
        try:
            wait(lambda: bus.name_has_owner(name))
            monitor = bus.get_object(name, "/org/batterymonitor/Monitor1")
            if mode == "atk-retain":
                wait(lambda: sample().get("Percent") == 0 and device in settings())
                toggle(True)
                wait(lambda: sample().get("Retained"))
                stamp = sample()["LastValidMs"]
                # Fixture freshness expires after 800 ms.
                wait(lambda: time.monotonic() * 1000 - stamp > 1100)
                old = sample()
                assert old["Availability"] == "stale" and old["LastPercent"] == 0
                assert old["LastValidMs"] == stamp and old["Fault"] == "timeout"
                assert old["Connection"] == old["Charge"] == "unknown" and "Percent" not in old
                toggle(False)
                assert sample()["Availability"] == "unavailable" and "LastPercent" not in sample()
                toggle(True)
                assert sample()["LastPercent"] == 0
                saved = Path(home, "battery-monitor", "settings.json").read_text()
                assert "LastPercent" not in saved and "LastValidMs" not in saved
            else:
                wait(lambda: sample()["Fault"] == "timeout")
                assert json.loads(settings())["devices"][0]["keepLast"]
                assert sample()["Availability"] == "unavailable"
                assert not {"Percent", "LastPercent", "LastValidMs", "Retained"}.intersection(sample())
        finally:
            proc.terminate()
            assert proc.wait(timeout=3) == 0
            wait(lambda: not bus.name_has_owner(name))
