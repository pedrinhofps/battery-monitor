#!/usr/bin/env python3
"""Linux Release measurements. Run only via the private session wrapper."""
import csv
import json
import os
from pathlib import Path
import platform
import subprocess as sp
import sys
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

if not __debug__:
    raise SystemExit("Run without Python -O so measurement checks are active")
if os.environ.get("BM_PRIVATE_RUN") != os.environ.get("HOME") or not os.environ.get("BM_PRIVATE_RUN"):
    raise SystemExit("Use tools/bench.sh for an isolated session")
build, output = map(lambda s: Path(s).resolve(), sys.argv[1:3])
mode = sys.argv[3]
if "CMAKE_BUILD_TYPE:STRING=Release" not in (build / "CMakeCache.txt").read_text():
    raise SystemExit("A Release build is required")
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
service = "org.batterymonitor.Service1"
desktop = "org.batterymonitor.Desktop1"
path = "/org/batterymonitor/Monitor1"
api = "org.batterymonitor.Monitor1"
props = "org.freedesktop.DBus.Properties"
ticks = os.sysconf("SC_CLK_TCK")
clock = time.monotonic
start = clock()
children = []
events = []


def record(event, **values):
    events.append(dict(t=round(clock()-start, 4), event=event, **values))
    output.with_suffix(".json").write_text(json.dumps(events, indent=1) + "\n")


def changed(interface, fields, invalid):
    if interface != api:
        return
    states = {str(k): [str(d["Connection"]), str(d["Availability"]), str(d["Fault"])]
              for k, d in fields.get("Devices", {}).items() if k.startswith("usb:") or k == "fixture"}
    if mode != "render":
        record("signal", fields=sorted(map(str, fields)), states=states)


bus.add_signal_receiver(changed, "PropertiesChanged", props, service, path)


def pump():
    while GLib.MainContext.default().iteration(False):
        pass


def until(test, timeout=6):
    end = clock() + timeout
    while not test():
        pump()
        if clock() >= end:
            raise TimeoutError(test)
        time.sleep(.005)


def launch(name, *args, owner=None, **env):
    t = clock()
    proc = sp.Popen([build/name, *args], env=dict(os.environ, **env), stdout=sp.DEVNULL)
    children.append(proc)
    if owner:
        until(lambda: bus.name_has_owner(owner) or proc.poll() is not None)
        assert proc.poll() is None
        record("owner", program=name, ms=round((clock()-t)*1000, 2))
    return proc


def stop(proc):
    if proc.poll() is None:
        t = clock()
        proc.terminate()
        try:
            proc.wait(timeout=6)
        except sp.TimeoutExpired:
            proc.kill()
            proc.wait()
            record("forced_exit", program=Path(proc.args[0]).name)
        record("exit", code=proc.returncode, ms=round((clock()-t)*1000, 2))


def sample(pid):
    root = Path("/proc", str(pid))
    stat = (root/"stat").read_text().rsplit(")", 1)[1].split()
    mem = {line.split(":")[0]: int(line.split()[1]) for line in
           (root/"smaps_rollup").read_text().splitlines()[1:]}
    return [mem["Rss"], mem["Pss"], mem["Private_Clean"] + mem["Private_Dirty"],
            int(stat[11]) + int(stat[12]), int(stat[17]), len(list((root/"fd").iterdir()))]


def measure(label, processes, seconds, interval=2, settle=3):
    record("phase", name=label, settle=settle, seconds=seconds)
    time.sleep(settle)
    pump()
    base = clock()
    for offset in range(0, seconds+1, interval):
        time.sleep(max(0, base+offset-clock()))
        pump()
        for role, pid in processes.items():
            writer.writerow([label, role, round(clock()-start, 4), *sample(pid)])
        raw.flush()


class Watcher(dbus.service.Object):
    registered = False

    @dbus.service.method("org.kde.StatusNotifierWatcher", in_signature="s")
    def RegisterStatusNotifierItem(self, item):
        self.registered = True


def hardware():
    bus.request_name("org.kde.StatusNotifierWatcher")
    watcher = Watcher(bus, "/StatusNotifierWatcher")
    proc = launch("battery-monitor-service", owner=service)
    measure("B", {"service": proc.pid}, 300, 5, 5)
    monitor = bus.get_object(service, path)
    revision = monitor.Get(api, "SettingsJson", dbus_interface=props)
    assert monitor.UpdateSettings(revision, "", '{"tray":true}', dbus_interface=api) == "ok"
    until(lambda: watcher.registered)
    measure("C", {"service": proc.pid}, 60, 2, 2)


def window(backend="software"):
    options = {"QT_QUICK_BACKEND": "software"} if backend == "software" else {"QSG_RHI_BACKEND": "opengl"}
    return launch("battery-monitor", "--size", "868x652", "--theme", "light", "--language", "en",
                  owner=desktop, QSG_INFO="1", **options)


def close_window(proc):
    bus.get_object(desktop, "/Desktop").Close(dbus_interface=desktop)
    assert proc.wait(timeout=5) == 0


def render():
    launch("battery-monitor-demo", "normal", "--panel", owner=service)
    monitor = bus.get_object(service, path)
    for backend in ("software", "opengl"):
        gui = window(backend)
        measure(backend, {"window": gui.pid}, 20, 1)
        # Exercise non-visual preference changes with identical cards.
        base = clock()
        revision = monitor.Get(api, "SettingsJson", dbus_interface=props)
        record("phase", name=backend+"-edits", seconds=15, settle=0)
        for i in range(151):
            time.sleep(max(0, base + i/10 - clock()))
            if i % 10 == 0:
                writer.writerow([backend+"-edits", "window", round(clock()-start, 4), *sample(gui.pid)])
            if i == 150:
                break
            assert monitor.UpdateSettings(revision, "", json.dumps({"tray": i % 2 == 0}),
                                          dbus_interface=api) == "ok"
            revision = monitor.Get(api, "SettingsJson", dbus_interface=props)
        pump()
        close_window(gui)


def session():
    proc = launch("service-fixture", owner=service)
    gui = window()
    measure("D", {"service": proc.pid, "window": gui.pid}, 30 if mode == "window" else 300, 5)
    close_window(gui)
    measure("E", {"service": proc.pid}, 30)
    if mode == "window":
        return
    for i in range(20):
        gui = window()
        time.sleep(.4)
        close_window(gui)
        writer.writerow(["F", "service", round(clock()-start, 4), *sample(proc.pid)])
    stop(proc)
    until(lambda: not bus.name_has_owner(service))
    gui = window()
    measure("J-offline", {"window": gui.pid}, 12)
    proc = launch("service-fixture", owner=service)
    measure("J-recovered", {"window": gui.pid, "service": proc.pid}, 14)
    close_window(gui)


def simulation():
    t = clock()
    core = sp.Popen([build/"bench-core"], stdout=sp.PIPE)
    children.append(core)
    assert core.stdout.readline() == b"ready\n"
    record("ready", program="bench-core", ms=round((clock()-t)*1000, 2))
    measure("A", {"core": core.pid}, 300, 5)
    assert core.wait(timeout=15) == 0
    record("rounds", each=32, providers=2)
    for label, state in [("K", "absent"), ("L", "timeout")]:
        proc = launch("service-fixture", owner=service, BATTERY_FIXTURE_STATE=state)
        measure(label, {"service": proc.pid}, 30)
        stop(proc)
        until(lambda: not bus.name_has_owner(service))


def widgets():
    plugin = "org.batterymonitor.panel"
    sp.run(["kpackagetool6", "-t", "Plasma/Applet", "-i", build/plugin], check=True)
    # Drive the real button in only the sandbox copy. No timer in the shipped applet.
    qml = Path(os.environ["XDG_DATA_HOME"], "plasma/plasmoids", plugin, "contents/ui/main.qml")
    source = qml.read_text().rstrip()[:-1]
    if mode == "control":
        # Same container and popup creation, no production QML, plugin, model or device cards.
        source = """
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.plasma.plasmoid
PlasmoidItem {
    id: root
    preferredRepresentation: compactRepresentation
    compactRepresentation: Controls.AbstractButton {
        Layout.minimumWidth: 32
        onClicked: root.expanded = !root.expanded
    }
    fullRepresentation: Rectangle {
        Layout.preferredWidth: 378
        Layout.preferredHeight: 370
    }
"""
    qml.write_text(source + """
    Timer {
        interval: 750
        running: Plasmoid.configuration.popupOnly
        onTriggered: root.compactRepresentationItem.click()
    }
    Component.onDestruction: console.log("BM_REMOVED")
    onExpandedChanged: if (root.expanded && Plasmoid.configuration.popupOnly) console.log("BM_POPUP_OPEN")
}
""")
    if mode == "toggle":
        qml.write_text(qml.read_text().replace("interval: 750", "interval: 1000; repeat: true; property int taps: 0")
                       .replace("onTriggered: root.compactRepresentationItem.click()",
                                "onTriggered: { root.compactRepresentationItem.click(); if (++taps === 60) stop() }"))
    launch("battery-monitor-demo", "normal", "--panel", owner=service)
    shell = sp.Popen(["plasmashell", "--no-respawn"])
    children.append(shell)
    until(lambda: bus.name_has_owner("org.kde.plasmashell"), 15)
    plasma = bus.get_object("org.kde.plasmashell", "/PlasmaShell")
    def script(code):
        return plasma.evaluateScript(code, dbus_interface="org.kde.PlasmaShell")
    time.sleep(5)
    script('var p=new Panel; p.location="top"; p.height=36')
    target = {"shell": shell.pid}
    panel = 'var p=panels().find(p=>p.location==="top");'
    add = 'var w=p.addWidget("org.batterymonitor.panel");'
    remove = 'for (var w of p.widgets()) w.remove()'
    if mode == "toggle":
        measure("empty", target, 10, 1, 6)
        script(panel + add + 'w.currentConfigGroup=["General"]; w.writeConfig("popupOnly",true)')
        measure("toggle", target, 62, 1, 0)
        measure("idle", target, 24, 2, 4)
        return
    if mode in ("control", "lifetime"):
        measure("cold", target, 8, 1, 6)
        for i in range(10):
            script(panel + add + 'w.currentConfigGroup=["General"]; w.writeConfig("popupOnly",true)')
            time.sleep(2)
            script(panel + remove)
            measure("after"+str(i), target, 2, 1, 2)
        measure("settled", target, 30, 2, 5)
        return
    if mode == "cycles":
        measure("cold", target, 10, 1, 6)
        for i in range(5):
            script(panel + add + 'w.currentConfigGroup=["General"]; w.writeConfig("popupOnly",true)')
            measure("open"+str(i), target, 5, 1, 3)
            script(panel + remove)
            measure("closed"+str(i), target, 5, 1, 4)
        return
    measure("G-empty", target, 24, 2, 6)
    script(panel + add)
    measure("G-inline", target, 24)
    script(panel + remove)
    measure("H-empty", target, 24, 2, 6)
    script(panel + add + 'w.currentConfigGroup=["General"]; w.writeConfig("popupOnly",true)')
    measure("H-popup", target, 24, 2, 5)
    script(panel + add + add)
    assert str(script(panel + 'print(p.widgets().length)')).strip() == "3"
    measure("I-three", target, 24)
    script(panel + remove)
    measure("I-removed", target, 24, 2, 6)


def main():
    if mode == "hardware":
        hardware()
    elif mode in ("widgets", "cycles", "lifetime", "control", "toggle"):
        widgets()
    elif mode == "simulation":
        simulation()
    elif mode in ("session", "window"):
        session()
    elif mode == "render":
        render()
    else:
        raise ValueError(mode)


if __name__ == "__main__":
    record("environment", kernel=platform.release(), system=platform.freedesktop_os_release()["PRETTY_NAME"],
           cpu=next(line.split(":")[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                    if line.startswith("model name")), hz=ticks, mode=mode,
           packages=sp.check_output(["pacman","-Q","plasma-workspace","qt6-base","qt6-declarative","hidapi","gcc"], text=True).splitlines(),
           build="Release", git=sp.check_output(["git","rev-parse","--short","HEAD"],text=True).strip())
    with output.with_suffix(".csv").open("w") as raw:
        writer = csv.writer(raw, lineterminator="\n")
        writer.writerow(["phase","role","seconds","rss_kib","pss_kib","private_kib","ticks","threads","fds"])
        try:
            main()
        finally:
            for proc in reversed(children):
                stop(proc)
