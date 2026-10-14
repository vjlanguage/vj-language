#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP gotoTargets/goto and stepInTargets/stepIn(targetId).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugGotoStepInFixture.vj"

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
    init, _ = read_until(
        lambda m: m.get("command") == "initialize" or m.get("event") == "initialized"
    )
    if init.get("command") == "initialize":
        assert init.get("body", {}).get("supportsGotoTargetsRequest") is True, init
        assert init.get("body", {}).get("supportsStepInTargetsRequest") is True, init
        read_until(lambda m: m.get("event") == "initialized")

    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send(
        "setBreakpoints",
        {"source": {"path": fixture}, "breakpoints": [{"line": 12}]},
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

    # Advance from ready=x onto the dual-call line.
    send("next")
    read_until(
        lambda m: m.get("event") == "stopped"
        and m.get("body", {}).get("reason") in ("step", "breakpoint")
    )

    send("stepInTargets", {"frameId": 0})
    targets_resp, _ = read_until(lambda m: m.get("command") == "stepInTargets")
    assert targets_resp.get("success"), targets_resp
    targets = targets_resp.get("body", {}).get("targets", [])
    assert len(targets) >= 2, targets

    # Step into the second CALL on the line (beta in source order).
    second = targets[1]
    send("stepIn", {"threadId": 1, "targetId": second["id"]})
    stopped, _ = read_until(lambda m: m.get("event") == "stopped")
    assert stopped.get("body", {}).get("reason") in ("step", "breakpoint"), stopped
    send("stackTrace", {"threadId": 1})
    stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
    top = stack["body"]["stackFrames"][0]["name"]
    assert "beta" in top, stack

    send("stepOut")
    read_until(lambda m: m.get("event") == "stopped")

    send(
        "gotoTargets",
        {"source": {"path": fixture}, "line": 9, "endLine": 16},
    )
    goto_targets, _ = read_until(lambda m: m.get("command") == "gotoTargets")
    assert goto_targets.get("success"), goto_targets
    gtargets = goto_targets.get("body", {}).get("targets", [])
    assert any(t.get("line") == 15 for t in gtargets), gtargets
    target15 = next(t for t in gtargets if t.get("line") == 15)

    send("goto", {"threadId": 1, "targetId": target15["id"]})
    read_until(lambda m: m.get("command") == "goto" and m.get("success"))
    gstop, _ = read_until(lambda m: m.get("event") == "stopped")
    assert gstop.get("body", {}).get("reason") == "goto", gstop
    send("stackTrace", {"threadId": 1})
    stack2, _ = read_until(lambda m: m.get("command") == "stackTrace")
    assert stack2["body"]["stackFrames"][0]["line"] == 15, stack2
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug goto/stepInTargets")
PY
