"""Stop only a disposable bus with an active fixture and client."""
import os
import subprocess as sp
import sys
import tempfile
import time

with tempfile.TemporaryDirectory() as home:
    daemon = sp.Popen(["dbus-daemon", "--session", "--nofork", "--print-address=1"], stdout=sp.PIPE, text=True)
    processes = [daemon]
    try:
        address = daemon.stdout.readline().strip()
        assert address
        env = dict(os.environ, HOME=home, DBUS_SYSTEM_BUS_ADDRESS=address, DBUS_SESSION_BUS_ADDRESS=address,
                   XDG_CONFIG_HOME=home, XDG_DATA_HOME=home, QT_QPA_PLATFORM="offscreen")
        service = sp.Popen([sys.argv[1]], env=env, stdout=sp.PIPE)
        processes.append(service)
        assert service.stdout.readline() == b"poll\n"
        gui = sp.Popen([sys.argv[2]], env=env)
        processes.append(gui)
        for _ in range(100):
            if "org.batterymonitor.Desktop1" in sp.check_output(["busctl", "--user", "list"], env=env, text=True):
                break
            time.sleep(.02)
        else:
            raise AssertionError("No desktop owner")
        assert service.stdout.readline() == b"poll\n"
        daemon.terminate()
        daemon.wait(timeout=3)
        assert service.wait(timeout=4) == 0
        assert gui.wait(timeout=4) == 0
    finally:
        for proc in reversed(processes):
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=4)
