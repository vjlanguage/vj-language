#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify Variables-panel array expand, setVariable on [i], and evaluate indexing.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugArrayExpandFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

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
    send("scopes", {"frameId": frame_id})
    scopes, _ = read_until(lambda m: m.get("command") == "scopes")
    locals_ref = next(
        s["variablesReference"]
        for s in scopes["body"]["scopes"]
        if s.get("name") == "Locals"
    )
    send("variables", {"variablesReference": locals_ref})
    vars_resp, _ = read_until(lambda m: m.get("command") == "variables")
    items = next(v for v in vars_resp["body"]["variables"] if v.get("name") == "items")
    items_ref = items.get("variablesReference") or 0
    assert items_ref > 0, items

    send("variables", {"variablesReference": items_ref})
    elems, _ = read_until(lambda m: m.get("command") == "variables")
    by_name = {v["name"]: v for v in elems["body"]["variables"]}
    assert "[0]" in by_name and "[1]" in by_name and "[2]" in by_name, by_name
    assert "10" in str(by_name["[0]"].get("value", "")), by_name

    send(
        "setVariable",
        {"variablesReference": items_ref, "name": "[1]", "value": "99"},
    )
    set_resp, _ = read_until(lambda m: m.get("command") == "setVariable")
    assert set_resp.get("success"), set_resp

    send("evaluate", {"expression": "items[1]", "frameId": frame_id})
    ev, _ = read_until(lambda m: m.get("command") == "evaluate")
    assert ev.get("success"), ev
    assert "99" in str(ev.get("body", {}).get("result", "")), ev

    send("evaluate", {"expression": "items[0] + items[2]", "frameId": frame_id})
    sum_ev, _ = read_until(lambda m: m.get("command") == "evaluate")
    assert sum_ev.get("success"), sum_ev
    assert "40" in str(sum_ev.get("body", {}).get("result", "")), sum_ev
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug array expand")
PY
