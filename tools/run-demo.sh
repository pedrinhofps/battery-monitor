#!/usr/bin/env bash
# The demo has a separate bus name and never starts hardware monitoring.
set -eu
cd "$(dirname "$0")/.."
scenario=${1:-normal}
if (( $# )); then shift; fi
case "$scenario" in
    normal|empty|stale|sleep|generic) ;;
    *) echo "Usage: $0 [normal|empty|stale|sleep|generic] [desktop options]" >&2; exit 1 ;;
esac
build/release/battery-monitor-demo "$scenario" &
demo=$!
cleanup_demo() {
    kill -TERM "$demo" 2>/dev/null || true
    wait "$demo" 2>/dev/null || true
}
trap cleanup_demo EXIT
build/release/battery-monitor --demo "$@"
