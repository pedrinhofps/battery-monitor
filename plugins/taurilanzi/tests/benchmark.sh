#!/bin/sh
set -eu
cd "$(dirname "$0")/../../.."
export TAURILANZI_SOURCE="${TAURILANZI_SOURCE:?Set TAURILANZI_SOURCE to the supported host checkout}"
exec dbus-run-session --config-file=plugins/taurilanzi/tests/bus.conf -- build/m172-tools/bin/python -B plugins/taurilanzi/tests/benchmark.py private
