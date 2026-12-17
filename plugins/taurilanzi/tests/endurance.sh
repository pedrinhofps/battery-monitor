#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../../.."
export TAURILANZI_SOURCE="${TAURILANZI_SOURCE:?Set TAURILANZI_SOURCE to the supported host checkout}"
out=$(mktemp -d "$PWD/build/evidence/m175-load.XXXXXX")
echo "$out"
pids=()
for scenario in one three wide open closed battery appearance; do
    SCENARIO=$scenario dbus-run-session --config-file=plugins/taurilanzi/tests/bus.conf -- \
        build/m172-tools/bin/python -B plugins/taurilanzi/tests/endurance.py private >"$out/$scenario.log" 2>&1 &
    pids+=($!)
done
status=0
for pid in "${pids[@]}"; do wait "$pid" || status=1; done
exit "$status"
