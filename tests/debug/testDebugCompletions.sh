#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP completions lists paused locals (and object fields).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugNestedSetVariableFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

BP_LINE=9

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
    init, _ = read_until(lambda m: m.get("command") == "initialize" or m.get("event") == "initialized")
    if init.get("command") == "initialize":
        assert init.get("body", {}).get("supportsCompletionsRequest") is True, init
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
            raise AssertionError("terminated before breakpoint")
        if msg.get("body", {}).get("reason") == "breakpoint":
            break
        send("continue")
        read_until(lambda m: m.get("command") == "continue")
    else:
        raise AssertionError("missing breakpoint")

    send("stackTrace", {"threadId": 1})
    stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
    frame_id = stack["body"]["stackFrames"][0]["id"]

    # Prefix "p" should include local `p`.
    send("completions", {"text": "p", "column": 2, "frameId": frame_id})
    comp, _ = read_until(lambda m: m.get("command") == "completions")
    assert comp.get("success"), comp
    labels = {t.get("label") for t in comp.get("body", {}).get("targets", [])}
    assert "p" in labels, labels

    # Field completions for `p.`
    send("completions", {"text": "p.", "column": 3, "frameId": frame_id})
    fields, _ = read_until(lambda m: m.get("command") == "completions")
    assert fields.get("success"), fields
    field_labels = {t.get("label") for t in fields.get("body", {}).get("targets", [])}
    assert "x" in field_labels and "y" in field_labels, field_labels
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug completions")
PY
