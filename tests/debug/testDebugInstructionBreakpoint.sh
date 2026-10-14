#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP setInstructionBreakpoints stops at a bytecode offset from stackTrace.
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

try:
    send("initialize", {"adapterID": "vj"})
    init, _ = read_until(lambda m: m.get("command") == "initialize" or m.get("event") == "initialized")
    if init.get("command") == "initialize":
        # Core initialize may not advertise the flag; extension does.
        read_until(lambda m: m.get("event") == "initialized")

    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))

    send("setFunctionBreakpoints", {"breakpoints": [{"name": "helper"}]})
    fbp, _ = read_until(lambda m: m.get("command") == "setFunctionBreakpoints")
    assert fbp.get("success") and fbp["body"]["breakpoints"][0].get("verified"), fbp

    send("configurationDone")
    read_until(lambda m: m.get("event") == "stopped")

    # Reach first helper entry via function breakpoint.
    iref = None
    for _ in range(10):
        send("continue")
        stopped, _ = read_until(
            lambda m: m.get("event") == "stopped"
            and m.get("body", {}).get("reason") in ("breakpoint", "step", "entry", "terminated")
        )
        if stopped.get("event") == "terminated" or stopped.get("body", {}).get("reason") == "terminated":
            raise AssertionError("terminated before helper")
        if stopped.get("body", {}).get("reason") != "breakpoint":
            continue
        send("stackTrace", {"threadId": 1})
        stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
        frames = stack.get("body", {}).get("stackFrames", [])
        if frames and frames[0].get("name") == "helper":
            iref = frames[0].get("instructionPointerReference")
            break
    assert iref and iref.startswith("m") and ":" in iref, iref

    # Replace function BPs with an instruction BP at the helper entry IP.
    send("setFunctionBreakpoints", {"breakpoints": []})
    read_until(lambda m: m.get("command") == "setFunctionBreakpoints")

    send(
        "setInstructionBreakpoints",
        {"breakpoints": [{"instructionReference": iref, "offset": 0}]},
    )
    ibp, _ = read_until(lambda m: m.get("command") == "setInstructionBreakpoints")
    assert ibp.get("success"), ibp
    assert ibp["body"]["breakpoints"][0].get("verified"), ibp

    # Second helper call should stop on the instruction breakpoint.
    hit_again = False
    for _ in range(8):
        send("continue")
        stopped, _ = read_until(
            lambda m: m.get("event") in ("stopped", "terminated")
        )
        if stopped.get("event") == "terminated":
            break
        if stopped.get("body", {}).get("reason") != "breakpoint":
            continue
        send("stackTrace", {"threadId": 1})
        stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
        frames = stack.get("body", {}).get("stackFrames", [])
        if frames and frames[0].get("name") == "helper":
            hit_again = True
            break
    assert hit_again, "did not stop again via instruction breakpoint"
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug instruction breakpoints")
PY
