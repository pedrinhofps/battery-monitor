#!/bin/bash
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: $0 BUILD OUTPUT_STEM hardware|simulation|session|window|render|widgets|cycles|lifetime|control|toggle" >&2
    exit 2
fi
build=$(realpath "$1")
out=$(realpath -m "$2")
mode=$3
mkdir -p "$(dirname "$out")"
if [[ $mode == hardware ]]; then
    exec 9<"$build/battery-monitor-service"
    flock -n 9 || exit 1
    if pgrep -f '^([^ ]*/)?(battery-monitor-service|battery-monitor-diagnostic|battery-probe-mchose|battery-experiment-atk|mchosectl)( |$)' >/dev/null ||
       busctl --user --list | grep '^org.batterymonitor.Service1 ' >/dev/null; then
        echo "Another monitor is active" >&2
        exit 1
    fi
fi
sandbox=$(mktemp -d /tmp/bm-bench.XXXXXX)
trap 'rm -rf -- "$sandbox"' EXIT
export BM_PRIVATE_RUN=$sandbox HOME=$sandbox XDG_CONFIG_HOME=$sandbox/config XDG_DATA_HOME=$sandbox/data XDG_CACHE_HOME=$sandbox/cache XDG_STATE_HOME=$sandbox/state
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
if [[ $mode == hardware ]]; then
    dbus-run-session -- python3 tools/bench.py "$build" "$out" "$mode"
else
    unset DISPLAY XAUTHORITY SESSION_MANAGER DBUS_SESSION_BUS_ADDRESS QT_QUICK_BACKEND QSG_RHI_BACKEND
    export XDG_RUNTIME_DIR=$sandbox/run WAYLAND_DISPLAY=bm-bench QT_QPA_PLATFORM=wayland QT_FORCE_STDERR_LOGGING=1
    mkdir -m700 "$XDG_RUNTIME_DIR"
    dbus-run-session -- bash -eu -s -- "$build" "$out" "$mode" <<'SESSION'
export DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS
env -u WAYLAND_DISPLAY kwin_wayland --virtual --no-lockscreen --no-global-shortcuts -s bm-bench >"$HOME/kwin.log" 2>&1 &
kwin=$!
trap 'kill "$kwin" 2>/dev/null || true; wait "$kwin" || true; pkill --env "HOME=$HOME" -x plasma_waitforn || true' EXIT
for attempt in {1..100}; do
    test -S "$XDG_RUNTIME_DIR/bm-bench" && break
    sleep .1
done
test -S "$XDG_RUNTIME_DIR/bm-bench"
python3 tools/bench.py "$@"
SESSION
fi
