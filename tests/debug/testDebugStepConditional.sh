#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify vj debug JSON protocol: line breakpoint, condition, and step-over.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugStepConditionalFixture.vj"
TMPDIR="${TMPDIR:-/tmp}/vj-debug-step-$$"
mkdir -p "$TMPDIR"
trap 'rm -rf "$TMPDIR"' EXIT

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

# Line of `x = 1;` in the fixture (1-based); condition sees x == 0.
BP_LINE=7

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
    return seq

def read_until(predicate, timeout=8.0):
    deadline = time.time() + timeout
    events = []
    while time.time() < deadline:
        line = proc.stdout.readline()
        if not line:
            err = proc.stderr.read()
            raise AssertionError(f"debug server closed early; stderr={err!r} events={events!r}")
        msg = json.loads(line)
        events.append(msg)
        if predicate(msg):
            return msg, events
    raise AssertionError(f"timeout waiting for message; events={events!r}")

send("initialize", {"adapterID": "vj"})
read_until(lambda m: m.get("type") == "event" and m.get("event") == "initialized")

send("launch", {"program": fixture})
read_until(lambda m: m.get("type") == "response" and m.get("command") == "launch" and m.get("success"))

send(
    "setBreakpoints",
    {
        "source": {"path": fixture},
        "breakpoints": [{"line": bp_line, "condition": "x == 0"}],
    },
)
bp_resp, _ = read_until(
    lambda m: m.get("type") == "response" and m.get("command") == "setBreakpoints"
)
assert bp_resp.get("success"), bp_resp
bps = bp_resp.get("body", {}).get("breakpoints", [])
assert bps and bps[0].get("verified"), bp_resp

send("configurationDone")
read_until(lambda m: m.get("type") == "event" and m.get("event") == "stopped")

send("continue")
stopped, _ = read_until(
    lambda m: m.get("type") == "event"
    and m.get("event") == "stopped"
    and m.get("body", {}).get("reason") == "breakpoint"
)
assert stopped["body"]["reason"] == "breakpoint", stopped

send("stackTrace", {"threadId": 1})
stack_at_bp, _ = read_until(
    lambda m: m.get("type") == "response" and m.get("command") == "stackTrace"
)
frames = stack_at_bp.get("body", {}).get("stackFrames", [])
assert frames and frames[0].get("line") == bp_line, stack_at_bp

send("next")
stepped, _ = read_until(
    lambda m: m.get("type") == "event"
    and m.get("event") == "stopped"
    and m.get("body", {}).get("reason") == "step"
)
assert stepped["body"]["reason"] == "step", stepped

send("stackTrace", {"threadId": 1})
stack_after_step, _ = read_until(
    lambda m: m.get("type") == "response" and m.get("command") == "stackTrace"
)
frames_after = stack_after_step.get("body", {}).get("stackFrames", [])
assert frames_after and frames_after[0].get("line") != bp_line, stack_after_step

send("disconnect")
proc.stdin.close()
proc.wait(timeout=5)
print("OK debug step + conditional breakpoint")
PY
