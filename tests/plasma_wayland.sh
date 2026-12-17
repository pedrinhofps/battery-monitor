#!/bin/bash
# Optional real-shell integration test. Requires a Release build and Plasma 6.
set -euo pipefail
build=$(realpath "${1:-build/release}")
test -x "$build/battery-monitor-demo"
payload=${2:-}
image=${3:-}
sandbox=$(mktemp -d /tmp/bm-panel.XXXXXX)
function remove_sandbox {
    # The activated document portal can release its FUSE mount after the bus exits.
    for attempt in {1..50}; do
        mountpoint -q "$sandbox/run/doc" || break
        sleep .1
    done
    rm -rf --one-file-system -- "$sandbox"
}
trap remove_sandbox EXIT
export HOME="$sandbox" XDG_RUNTIME_DIR="$sandbox/run" XDG_CONFIG_HOME="$sandbox/.config"
export XDG_DATA_HOME="$sandbox/data" XDG_CACHE_HOME="$sandbox/cache" XDG_STATE_HOME="$sandbox/state"
mkdir -m700 "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME"
unset DISPLAY SESSION_MANAGER XAUTHORITY DBUS_SESSION_BUS_ADDRESS
export WAYLAND_DISPLAY=bm-test QT_QPA_PLATFORM=wayland XDG_SESSION_TYPE=wayland QT_FORCE_STDERR_LOGGING=1
# Set the display before D-Bus activation. Never send scripts to the login session.
dbus-run-session -- bash -eu -s -- "$build" "$payload" "$image" <<'SESSION'
build=$1
export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"
id=org.batterymonitor.panel
if [[ -n $2 ]]; then
    kpackagetool6 -t Plasma/Applet -i "$2/usr/share/plasma/plasmoids/$id"
else
    kpackagetool6 -t Plasma/Applet -i "$build/$id"
fi
env -u WAYLAND_DISPLAY kwin_wayland --virtual --no-lockscreen --no-global-shortcuts -s bm-test >"$HOME/kwin.log" 2>&1 &
kwin=$!
cleanup() {
    kill ${shell:-} ${demo:-} "$kwin" 2>/dev/null || true
    wait || true
    pkill --env "HOME=$HOME" -x plasma_waitforn 2>/dev/null || true
}
trap cleanup EXIT
for attempt in {1..100}; do
    test -S "$XDG_RUNTIME_DIR/bm-test" && break
    sleep .1
done
test -S "$XDG_RUNTIME_DIR/bm-test"
"$build/battery-monitor-demo" normal --panel & demo=$!
if [[ -n $2 ]]; then
    "$2/usr/bin/battery-monitor" --demo --capture "$HOME/native.png"
    test -s "$HOME/native.png"
fi
if [[ -n $3 ]]; then
    "$3" --demo --language pt_BR --theme dark --capture "$HOME/portable.png"
    test -s "$HOME/portable.png"
fi
function start_shell {
    plasmashell --no-respawn >>"$HOME/plasma.log" 2>&1 & shell=$!
    for attempt in {1..100}; do
        if script 'print(panels().length)' 2>/dev/null | grep -Eq "[1-9]"; then return; fi
        sleep .2
    done
    tail -25 "$HOME/plasma.log"
    exit 1
}
function script {
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
        --method org.kde.PlasmaShell.evaluateScript "$1"
}
start_shell
script 'var a=new Panel; a.location="top"; a.height=32; var b=new Panel; b.location="left"; b.height=44;
var w=a.addWidget("org.batterymonitor.panel"); w.currentConfigGroup=["General"];
w.writeConfig("manual",true); w.writeConfig("selectedIds",["4","1"]); w.writeConfig("customOrder",["4","1"]);
var v=b.addWidget("org.batterymonitor.panel"); v.currentConfigGroup=["General"]; v.writeConfig("popupOnly",true)'
sleep 2
kill "$shell"
wait "$shell" || true
start_shell
sleep 2
script 'var result=[]; for (var p of panels()) for(var w of p.widgets()) if(w.type==="org.batterymonitor.panel") {
w.currentConfigGroup=["General"]; result.push(p.location+"="+(w.readConfig("manual") || false)+":"+w.readConfig("selectedIds")+":"+w.readConfig("customOrder")+":"+(w.readConfig("popupOnly") || false))}
print(result.sort().join("|"))' | tee "$HOME/result"
grep -Fq 'left=false:::true|top=true:4,1:4,1:false' "$HOME/result"
script 'panels().find(p=>p.location==="left").widgets()[0].remove()'
kill -0 "$demo"
if grep -E 'org.batterymonitor.panel/.*(Error|Binding loop|not installed|not found)' "$HOME/plasma.log"; then exit 1; fi
SESSION
