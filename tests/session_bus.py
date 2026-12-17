"""Run only under dbus-run-session with the synthetic service executable."""
import json
import os
os.environ["DBUS_SYSTEM_BUS_ADDRESS"] = os.environ["DBUS_SESSION_BUS_ADDRESS"]
import subprocess
import sys

name = "org.batterymonitor.Service1"
path = "/org/batterymonitor/Monitor1"
interface = "org.batterymonitor.Monitor1"
command = ["busctl", "--user", "--json=short", "get-property", name, path, interface, "Devices"]


def read(output):
    result = json.loads(output)
    assert result["type"] == "a{sv}"
    return {k: v["data"] for k, v in result["data"]["fixture"]["data"].items()}


service = subprocess.Popen([sys.argv[1]], stdout=subprocess.PIPE, text=True)
clients = []
try:
    assert service.stdout.readline().strip() == "poll"
    for _ in range(2):
        clients.append(subprocess.Popen(["gdbus", "monitor", "--session", "--dest", name,
                                         "--object-path", path], stdout=subprocess.PIPE, text=True))
    duplicate = subprocess.run([sys.argv[1]], capture_output=True, timeout=2)
    assert duplicate.returncode == 2 and not duplicate.stdout
    initial = [subprocess.Popen(command, stdout=subprocess.PIPE) for _ in range(5)]
    for client in initial:
        state = read(client.communicate(timeout=1)[0])
        assert state["Percent"] == 0 and state["Availability"] == "current"
        assert state["Experimental"] and state["Charge"] == "charging"
    write = subprocess.run(["busctl", "--user", "set-property", name, path, interface,
                            "Devices", "a{sv}", "0"], capture_output=True)
    assert write.returncode != 0
    # Seven scheduled polls, including two unchanged samples after reconnection.
    for _ in range(6):
        assert service.stdout.readline().strip() == "poll"
    state = read(subprocess.check_output(command))
    assert state["Percent"] == 73 and "LastPercent" not in state
    service.terminate()
    extra, _ = service.communicate(timeout=2)
    assert not extra and service.returncode == 0
    for client in clients:
        client.terminate()
        output = client.communicate(timeout=2)[0]
        signals = [s for s in output.splitlines() if "PropertiesChanged" in s]
        # The fixture announces its poll before D-Bus delivers the initial state.
        # A fast subscriber can see that publication as well as the five transitions.
        if len(signals) == 6:
            initial_signal = signals.pop(0)
            assert all(field in initial_signal for field in (
                "'Availability': <'current'>", "'Charge': <'charging'>", "'Percent': <0>")), output
        assert len(signals) == 5, output
        assert "stale" in signals[0] and "LastPercent" in signals[0] and "timeout" in signals[0]
        assert "unavailable" in signals[1] and "Percent" not in signals[1]
        assert "current" in signals[2] and "72" in signals[2]
        assert "usb" in signals[2] and "wireless" in signals[4]
        assert "absent" in signals[3] and "Percent" not in signals[3]
        assert "73" in signals[4]
    assert subprocess.run(command, capture_output=True).returncode != 0
finally:
    for process in [service, *clients]:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=2)
