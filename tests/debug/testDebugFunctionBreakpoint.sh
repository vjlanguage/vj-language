#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP function breakpoints stop at function entry.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugStepConditionalFixture.vj"
TMPDIR="${TMPDIR:-/tmp}/vj-debug-func-bp-$$"
mkdir -p "$TMPDIR"
trap 'rm -rf "$TMPDIR"' EXIT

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
    "setFunctionBreakpoints",
    {"breakpoints": [{"name": "helper"}]},
)
fbp_resp, _ = read_until(
    lambda m: m.get("type") == "response" and m.get("command") == "setFunctionBreakpoints"
)
assert fbp_resp.get("success"), fbp_resp
fbps = fbp_resp.get("body", {}).get("breakpoints", [])
assert fbps and fbps[0].get("verified"), fbp_resp

# Line BPs must not wipe function BPs.
send(
    "setBreakpoints",
    {
        "source": {"path": fixture},
        "breakpoints": [{"line": 7}],
    },
)
read_until(lambda m: m.get("type") == "response" and m.get("command") == "setBreakpoints")

send("configurationDone")
read_until(lambda m: m.get("type") == "event" and m.get("event") == "stopped")

# Continue past entry / first line stop until we hit helper entry via function BP
# or the line BP at x=1. Prefer function BP: continue until stack shows helper.
hit_helper = False
for _ in range(8):
    send("continue")
    stopped, _ = read_until(
        lambda m: m.get("type") == "event"
        and m.get("event") == "stopped"
        and m.get("body", {}).get("reason") in ("breakpoint", "step", "entry")
    )
    reason = stopped.get("body", {}).get("reason")
    if reason != "breakpoint":
        continue
    send("stackTrace", {"threadId": 1})
    stack, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "stackTrace"
    )
    frames = stack.get("body", {}).get("stackFrames", [])
    if frames and frames[0].get("name") == "helper":
        hit_helper = True
        break

assert hit_helper, "did not stop inside helper via function breakpoint"

send("disconnect")
proc.stdin.close()
proc.wait(timeout=5)
print("OK debug function breakpoint")
PY
