#!/bin/bash
# Run the staged applet against simulated readings without changing the user's panel.
set -eu
build=$(realpath "${1:-build/release}")
id=org.batterymonitor.panel
test -x "$build/battery-monitor-demo" && test -f "$build/$id/contents/bridge/libbatterybridge.so" || {
    echo "Build with BUILD_DESKTOP and BUILD_TESTING enabled." >&2
    exit 1
}
sandbox=$(mktemp -d)
trap 'rm -rf -- "$sandbox"' EXIT
export HOME="$sandbox"
export XDG_DATA_HOME="$sandbox/data" XDG_CONFIG_HOME="$sandbox/config" XDG_CACHE_HOME="$sandbox/cache"
mkdir -p "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME"
dbus-run-session -- bash -eu -c '
    export DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS
    kpackagetool6 -t Plasma/Applet -i "$1/$2"
    "$1/battery-monitor-demo" stale --panel &
    demo=$!
    trap "kill $demo 2>/dev/null || true; wait $demo || true" EXIT
    plasmawindowed "$2"
' preview "$build" "$id"
