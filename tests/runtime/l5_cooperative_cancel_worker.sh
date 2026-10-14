#!/bin/sh
# Test-only worker protocol fixture. It waits for the shared cancellation byte
# and exits through the worker's cooperative cancellation status.
marker="tests/runtime/l5_cooperative_cancel_worker.started"
: > "$marker"
exec python3 - "${10}" <<'PY'
import sys
import time

while True:
    with open(sys.argv[1], "rb") as cancel:
        if cancel.read(1) != b"\x00":
            raise SystemExit(77)
    time.sleep(0.01)
PY
