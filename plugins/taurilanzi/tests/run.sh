#!/bin/sh
set -eu
cd "$(dirname "$0")/../../.."
export TAURILANZI_SOURCE="${TAURILANZI_SOURCE:?Set TAURILANZI_SOURCE to the supported host checkout}"
test "$(git -C "$TAURILANZI_SOURCE" rev-parse HEAD)" = 158e7f7866d1f699aa521ad81a08c880d5c5dff7
exec build/m172-tools/bin/python -u plugins/taurilanzi/tests/integration.py
