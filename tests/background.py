"""DBusMenu, window lifecycle and XDG autostart on an isolated bus and XDG tree."""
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
watcher = "org.kde.StatusNotifierWatcher"
service = "org.batterymonitor.Service1"
desktop = "org.batterymonitor.Desktop1"
api = "org.batterymonitor.Monitor1"
props = "org.freedesktop.DBus.Properties"
items = []


class Watcher(dbus.service.Object):
    @dbus.service.method(watcher, in_signature="s", sender_keyword="sender")
    def RegisterStatusNotifierItem(self, path, sender=None):
        items.append((sender, path))


def wait(predicate):
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        GLib.MainContext.default().iteration(False)
        if predicate():
            return
        time.sleep(.01)
    raise AssertionError(predicate)


def edit(**patch):
    revision = monitor.Get(api, "SettingsJson", dbus_interface=props)
    assert monitor.UpdateSettings(revision, "", json.dumps(patch), dbus_interface=api) == "ok"


def close():
    window = bus.get_object(desktop, "/Desktop")
    window.Close(dbus_interface=desktop)
    wait(lambda: not bus.name_has_owner(desktop))


host = Watcher(bus, "/StatusNotifierWatcher")
bus.request_name(watcher)
with tempfile.TemporaryDirectory() as folder:
    entry = Path(folder, "autostart", "battery-monitor.desktop")
    env = dict(os.environ, BATTERY_TEST_HOME=folder, XDG_CONFIG_HOME=folder, XDG_DATA_HOME=folder,
               QT_QPA_PLATFORM="offscreen", DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
    proc = subprocess.Popen([sys.argv[1]], env=env, stdout=subprocess.PIPE)
    try:
        assert proc.stdout.readline() == b"poll\n"
        monitor = bus.get_object(service, "/org/batterymonitor/Monitor1")
        assert not entry.exists()
        entry.parent.mkdir()
        outside = Path(folder, "outside")
        outside.write_text("untouched")
        entry.symlink_to(outside)
        before = monitor.Get(api, "SettingsJson", dbus_interface=props)
        assert monitor.UpdateSettings(before, "", '{"autostart":false}', dbus_interface=api) == "storage"
        assert outside.read_text() == "untouched" and entry.is_symlink()
        assert before == monitor.Get(api, "SettingsJson", dbus_interface=props)
        entry.unlink()
        for flag in [True, False, True, False]:
            edit(autostart=flag)
            assert entry.stat().st_mode & 0o077 == 0
            assert ('Hidden=false' if flag else 'Hidden=true') in entry.read_text()
            if flag:
                assert 'Exec="' + str(Path(sys.argv[1]).resolve()) + '"' in entry.read_text()
            else:
                assert "Exec=" not in entry.read_text()
            assert monitor.Get(api, "AutostartActive", dbus_interface=props) == flag

        gui = subprocess.Popen([sys.argv[2]], env=env)
        wait(lambda: bus.name_has_owner(desktop))
        assert subprocess.run([sys.argv[2], "--page", "settings"], env=env, timeout=4).returncode == 0
        assert gui.poll() is None
        close()
        assert gui.wait(timeout=3) == 0 and proc.poll() is None
        edit(close="hide", language="en")
        wait(lambda: items)
        owner, path = items[-1]
        item = bus.get_object(owner, path)
        assert item.Get("org.kde.StatusNotifierItem", "Menu", dbus_interface=props) == "/Menu"
        menu = dbus.Interface(bus.get_object(owner, "/Menu"), "com.canonical.dbusmenu")
        layout = menu.GetLayout(0, -1, dbus.Array([], signature="s"))[1]
        assert [child[1]["label"] for child in layout[2]] == [
            "Open Battery Monitor", "Settings", "Stop monitoring"]
        menu.Event(2, "clicked", dbus.Int32(0, variant_level=1), dbus.UInt32(0))
        wait(lambda: bus.name_has_owner(desktop))
        wait(lambda: not bus.name_has_owner(owner))
        edit(tray=True, language="pt_BR")
        wait(lambda: len(items) >= 2)
        close()
        assert proc.poll() is None
        owner, path = items[-1]
        menu = dbus.Interface(bus.get_object(owner, "/Menu"), "com.canonical.dbusmenu")
        layout = menu.GetLayout(0, -1, dbus.Array([], signature="s"))[1]
        assert [child[1]["label"] for child in layout[2]] == [
            "Abrir Battery Monitor", "Configurações", "Encerrar monitoramento"]
        bus.get_object(owner, path).Activate(0, 0, dbus_interface="org.kde.StatusNotifierItem")
        wait(lambda: bus.name_has_owner(desktop))
        edit(close="quit")
        time.sleep(.3)
        close()
        assert proc.wait(timeout=3) == 0
        assert not bus.name_has_owner(service)

        # A new session restores the tray, but must never repeat the old close action.
        items.clear()
        proc = subprocess.Popen([sys.argv[1]], env=env, stdout=subprocess.PIPE)
        assert proc.stdout.readline() == b"poll\n"
        wait(lambda: items)
        owner, path = items[-1]
        gui = subprocess.Popen([sys.argv[2]], env=env)
        wait(lambda: bus.name_has_owner(desktop))
        time.sleep(.3)
        menu = dbus.Interface(bus.get_object(owner, "/Menu"), "com.canonical.dbusmenu")
        menu.Event(3, "clicked", dbus.Int32(0, variant_level=1), dbus.UInt32(0))
        assert proc.wait(timeout=3) == 0
        assert gui.wait(timeout=3) == 0
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=3)
