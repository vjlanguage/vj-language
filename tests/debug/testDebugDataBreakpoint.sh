#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP data breakpoints stop when a watched local changes.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugDataBreakpointFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

# 1-based line of `let arm = x;`
BP_LINE=4

python3 - "$VJ" "$FIXTURE" "$BP_LINE" <<'PY'
import json, subprocess, sys, time

vj, fixture, bp_line = sys.argv[1], sys.argv[2], int(sys.argv[3])
proc = subprocess.Popen(
    [vj, "debug", fixture],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    text=True,
    bufsize=1,
)
seq = 0

def send(command, args=None):
    global seq
    seq += 1
    msg = {"seq": seq, "type": "request", "command": command}
    if args is not None:
        msg["arguments"] = args
    proc.stdin.write(json.dumps(msg) + "\n")
    proc.stdin.flush()

def read_until(predicate, timeout=8.0):
    deadline = time.time() + timeout
    events = []
    while time.time() < deadline:
        line = proc.stdout.readline()
        if not line:
            err = proc.stderr.read()
            raise AssertionError(f"closed early; stderr={err!r} events={events!r}")
        msg = json.loads(line)
        events.append(msg)
        if predicate(msg):
            return msg, events
    raise AssertionError(f"timeout; events={events!r}")

try:
    send("initialize", {"adapterID": "vj"})
    read_until(lambda m: m.get("event") == "initialized")
    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send(
        "setBreakpoints",
        {"source": {"path": fixture}, "breakpoints": [{"line": bp_line}]},
    )
    read_until(lambda m: m.get("command") == "setBreakpoints" and m.get("success"))
    send("configurationDone")

    for _ in range(12):
        msg, _ = read_until(lambda m: m.get("event") in ("stopped", "terminated"))
        if msg.get("event") == "terminated":
            raise AssertionError("terminated before line breakpoint")
        if msg.get("body", {}).get("reason") == "breakpoint":
            break
        send("continue")
        read_until(lambda m: m.get("command") == "continue")
    else:
        raise AssertionError("missing line breakpoint stop")

    send("dataBreakpointInfo", {"name": "x", "variablesReference": 1000})
    info, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "dataBreakpointInfo"
    )
    assert info.get("success"), info
    data_id = info.get("body", {}).get("dataId")
    assert data_id == "x", info

    send(
        "setDataBreakpoints",
        {"breakpoints": [{"dataId": data_id, "accessType": "write"}]},
    )
    dbp, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "setDataBreakpoints"
    )
    assert dbp.get("success"), dbp
    bps = dbp.get("body", {}).get("breakpoints", [])
    assert bps and bps[0].get("verified"), dbp

    send("continue")
    read_until(lambda m: m.get("command") == "continue")
    stopped, _ = read_until(
        lambda m: m.get("event") in ("stopped", "terminated")
    )
    assert stopped.get("event") == "stopped", stopped
    assert stopped.get("body", {}).get("reason") == "data breakpoint", stopped
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug data breakpoint")
PY
