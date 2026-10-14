#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP setVariable updates paused locals (int / bool / string).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugSetVariableFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

# 1-based line of `let probe = x;`
BP_LINE=6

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
            raise AssertionError(
                f"debug server closed early; stderr={err!r} events={events!r}"
            )
        msg = json.loads(line)
        events.append(msg)
        if predicate(msg):
            return msg, events
    raise AssertionError(f"timeout waiting for message; events={events!r}")

try:
    send("initialize", {"adapterID": "vj"})
    read_until(lambda m: m.get("type") == "event" and m.get("event") == "initialized")

    send("launch", {"program": fixture})
    read_until(
        lambda m: m.get("type") == "response"
        and m.get("command") == "launch"
        and m.get("success")
    )

    send(
        "setBreakpoints",
        {
            "source": {"path": fixture},
            "breakpoints": [{"line": bp_line}],
        },
    )
    bp_resp, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "setBreakpoints"
    )
    assert bp_resp.get("success"), bp_resp

    send("configurationDone")
    for _ in range(12):
        msg, _ = read_until(
            lambda m: m.get("type") == "event"
            and m.get("event") in ("stopped", "terminated")
        )
        if msg.get("event") == "terminated":
            raise AssertionError("terminated before breakpoint")
        if msg.get("body", {}).get("reason") == "breakpoint":
            break
        send("continue")
        read_until(
            lambda m: m.get("type") == "response" and m.get("command") == "continue"
        )
    else:
        raise AssertionError("missing breakpoint stop")

    send("stackTrace", {"threadId": 1})
    stack, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "stackTrace"
    )
    frames = stack.get("body", {}).get("stackFrames", [])
    assert frames, stack
    frame_id = frames[0]["id"]

    send("scopes", {"frameId": frame_id})
    scopes, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "scopes"
    )
    locals_ref = None
    for scope in scopes.get("body", {}).get("scopes", []):
        if scope.get("name") == "Locals":
            locals_ref = scope.get("variablesReference")
            break
    assert locals_ref, scopes

    def set_var(name, value):
        send(
            "setVariable",
            {
                "variablesReference": locals_ref,
                "name": name,
                "value": value,
            },
        )
        resp, _ = read_until(
            lambda m: m.get("type") == "response" and m.get("command") == "setVariable"
        )
        assert resp.get("success"), resp
        return resp.get("body", {})

    body_x = set_var("x", "42")
    assert "42" in str(body_x.get("value", "")), body_x

    body_flag = set_var("flag", "true")
    assert "true" in str(body_flag.get("value", "")).lower(), body_flag

    body_label = set_var("label", '"after"')
    assert "after" in str(body_label.get("value", "")), body_label

    send("variables", {"variablesReference": locals_ref})
    vars_resp, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "variables"
    )
    by_name = {
        v.get("name"): v.get("value", "")
        for v in vars_resp.get("body", {}).get("variables", [])
        if v.get("name")
    }
    assert "42" in str(by_name.get("x", "")), by_name
    assert "true" in str(by_name.get("flag", "")).lower(), by_name
    assert "after" in str(by_name.get("label", "")), by_name

    send("evaluate", {"expression": "x", "frameId": frame_id})
    ev, _ = read_until(
        lambda m: m.get("type") == "response" and m.get("command") == "evaluate"
    )
    assert ev.get("success"), ev
    assert "42" in str(ev.get("body", {}).get("result", "")), ev
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug setVariable")
PY
