#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP logpoints emit Output and continue (no stop on the log line).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugLogpointFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

# 1-based: logpoint on `let probe = x;`, stop BP on `let done = probe;`
LOG_LINE=4
STOP_LINE=6

python3 - "$VJ" "$FIXTURE" "$LOG_LINE" "$STOP_LINE" <<'PY'
import json, subprocess, sys, time

vj, fixture, log_line, stop_line = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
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
    init, _ = read_until(lambda m: m.get("event") == "initialized" or (
        m.get("command") == "initialize" and m.get("success")))
    # Drain initialized if initialize response came first.
    if init.get("command") == "initialize":
        read_until(lambda m: m.get("event") == "initialized")

    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send(
        "setBreakpoints",
        {
            "source": {"path": fixture},
            "breakpoints": [
                {"line": log_line, "logMessage": "x={x}"},
                {"line": stop_line},
            ],
        },
    )
    read_until(lambda m: m.get("command") == "setBreakpoints" and m.get("success"))
    send("configurationDone")

    saw_output = False
    for _ in range(16):
        msg, _ = read_until(
            lambda m: m.get("event") in ("stopped", "terminated", "output")
        )
        if msg.get("event") == "output":
            text = str(msg.get("body", {}).get("output", ""))
            assert "7" in text, msg
            saw_output = True
            continue
        if msg.get("event") == "terminated":
            raise AssertionError(f"terminated before stop BP; output={saw_output}")
        reason = msg.get("body", {}).get("reason")
        if reason == "breakpoint":
            send("stackTrace", {"threadId": 1})
            stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
            line = stack["body"]["stackFrames"][0]["line"]
            assert line == stop_line, (line, stack)
            break
        send("continue")
        read_until(lambda m: m.get("command") == "continue")
    else:
        raise AssertionError("missing stop after logpoint")

    assert saw_output, "logpoint did not emit Output event"
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug logpoint")
PY
