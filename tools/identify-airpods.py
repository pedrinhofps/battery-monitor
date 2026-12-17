"""One read-only snapshot of running owners. Never print addresses, names or paths."""
import json
import time

import dbus

manager = "org.freedesktop.DBus.ObjectManager"
props = "org.freedesktop.DBus.Properties"
podsd = "io.github.madeitdisfar.Podsd"
power = "org.freedesktop.UPower"
devices = {}


def read(bus, name, path, interface, method, *args):
    # A unique destination cannot auto-start an absent service.
    owner = bus.get_name_owner(name)
    return bus.call_blocking(owner, path, interface, method, "s" if args else "", args, timeout=3)


def report(bus, name, callback):
    try:
        if not bus.name_has_owner(name):
            return "inactive"
        return callback(bus)
    except dbus.DBusException:
        return "unavailable"


def blue(bus):
    objects = read(bus, "org.bluez", "/", manager, "GetManagedObjects")
    rows = []
    for path, interfaces in objects.items():
        device = interfaces.get("org.bluez.Device1", {})
        if not device.get("Connected") or not device.get("Address"):
            continue
        number = len(rows) + 1
        devices[str(device["Address"]).upper()] = number
        devices[str(path)] = number
        rows.append(dict(id=number, percentage=interfaces.get("org.bluez.Battery1", {}).get("Percentage")))
    return rows


def upower(bus):
    rows = []
    for path in read(bus, power, "/org/freedesktop/UPower", power, "EnumerateDevices"):
        d = read(bus, power, path, props, "GetAll", power + ".Device")
        if not d.get("IsPresent") or d.get("PowerSupply", True):
            continue
        native = str(d.get("NativePath", ""))
        number = devices.get(native) or devices.get(str(d.get("Serial", "")).upper())
        if number or d.get("Type") in (17, 19):
            rows.append(dict(id=number, percentage=d.get("Percentage"), state=d.get("State"),
                             batteryLevel=d.get("BatteryLevel")))
    return rows


def parts(bus):
    rows = []
    objects = read(bus, podsd, "/io/github/madeitdisfar/Podsd", manager, "GetManagedObjects")
    for interfaces in objects.values():
        d = interfaces.get(podsd + ".Device1", {})
        if not d.get("Connected"):
            continue
        source = d.get("BatterySource")
        stamp = d.get("BatteryCaseTime")
        row = dict(id=devices.get(str(d.get("Address", "")).upper()), ready=bool(d.get("Ready")),
                   source=str(source) if source in ("ble", "aacp") else None,
                   caseAgeSeconds=int(time.time()) - stamp if stamp else None)
        for key in ("BatteryLeft", "BatteryRight", "BatteryCase", "ChargingLeft",
                    "ChargingRight", "ChargingCase", "BatteryCaseLive"):
            value = d.get(key)
            row[key] = bool(value) if isinstance(value, dbus.Boolean) else (
                int(value) if isinstance(value, dbus.Int32) and 0 <= value <= 100 else None)
        rows.append(row)
    return rows


if __name__ == "__main__":
    system = dbus.SystemBus()
    print(json.dumps(dict(bluez=report(system, "org.bluez", blue),
                          upower=report(system, power, upower),
                          podsd=report(dbus.SessionBus(), podsd, parts)), indent=2))
