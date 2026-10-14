#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP evaluate can invoke callables (helper(n)).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugInstructionBreakpointFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

python3 - "$VJ" "$FIXTURE" <<'PY'
import json, subprocess, sys, time

vj, fixture = sys.argv[1], sys.argv[2]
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

def evaluate(expr, frame_id):
    send("evaluate", {"expression": expr, "frameId": frame_id, "context": "repl"})
    resp, _ = read_until(lambda m: m.get("command") == "evaluate")
    assert resp.get("success"), (expr, resp)
    return str(resp.get("body", {}).get("result", ""))

try:
    send("initialize", {"adapterID": "vj"})
    read_until(lambda m: m.get("event") == "initialized")
    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send(
        "setBreakpoints",
        {"source": {"path": fixture}, "breakpoints": [{"line": 7}]},
    )
    read_until(lambda m: m.get("command") == "setBreakpoints" and m.get("success"))
    send("configurationDone")

    for _ in range(12):
        msg, _ = read_until(lambda m: m.get("event") in ("stopped", "terminated"))
        if msg.get("event") == "terminated":
            raise AssertionError("terminated before breakpoint")
        if msg.get("body", {}).get("reason") == "breakpoint":
            break
        send("continue")
    else:
        raise AssertionError("missing breakpoint")

    send("stackTrace", {"threadId": 1})
    stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
    frame_id = stack["body"]["stackFrames"][0]["id"]

    assert "42" in evaluate("helper(41)", frame_id)
    assert "3" in evaluate("helper(helper(1))", frame_id)
    assert "true" in evaluate("helper(1) == 2", frame_id).lower()
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug eval call")
PY
