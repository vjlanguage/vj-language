#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP Variables expansion for generation-tagged typed Map/Set handles.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugMapExpandFixture.vj"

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

def read_until(predicate, timeout=10.0):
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
    read_until(lambda m: m.get("event") == "initialized" or m.get("command") == "initialize")
    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send(
        "setFunctionBreakpoints",
        {"breakpoints": [{"name": "holdForDebug"}]},
    )
    read_until(lambda m: m.get("command") == "setFunctionBreakpoints" and m.get("success"))
    send("configurationDone")

    for _ in range(16):
        msg, _ = read_until(lambda m: m.get("event") in ("stopped", "terminated"))
        if msg.get("event") == "terminated":
            raise AssertionError("terminated before function breakpoint")
        if msg.get("body", {}).get("reason") in ("breakpoint", "function breakpoint"):
            break
        send("continue")
    else:
        raise AssertionError("missing function breakpoint")

    # Function-entry stops can precede local/debug-info visibility; step once.
    send("next", {"threadId": 1})
    read_until(lambda m: m.get("command") == "next")
    read_until(lambda m: m.get("event") == "stopped")

    send("stackTrace", {"threadId": 1})
    st, _ = read_until(lambda m: m.get("command") == "stackTrace" and m.get("success"))
    frames = st.get("body", {}).get("stackFrames") or []
    assert frames, st
    frame = next((f for f in frames if "holdForDebug" in str(f.get("name", ""))), frames[0])
    frame_id = frame["id"]

    send("scopes", {"frameId": frame_id})
    sc, _ = read_until(lambda m: m.get("command") == "scopes" and m.get("success"))
    scopes = sc.get("body", {}).get("scopes") or []
    locals_ref = next(s["variablesReference"] for s in scopes if s.get("name") == "Locals")

    send("variables", {"variablesReference": locals_ref})
    vars_msg, _ = read_until(lambda m: m.get("command") == "variables" and m.get("success"))
    variables = vars_msg.get("body", {}).get("variables") or []
    by_name = {v.get("name"): v for v in variables}

    plain = by_name.get("plain")
    map_id = by_name.get("mapId")
    set_id = by_name.get("setId")
    assert plain is not None, variables
    assert map_id is not None, variables
    assert set_id is not None, variables

    # Bare int must not look like a Map/Set.
    assert plain.get("variablesReference", 0) in (0, None), plain
    assert "Map(" not in str(plain.get("value")), plain
    assert "Set(" not in str(plain.get("value")), plain

    assert "Map(" in str(map_id.get("value")), map_id
    assert map_id.get("variablesReference", 0) not in (0, None), map_id
    assert "Set(" in str(set_id.get("value")), set_id
    assert set_id.get("variablesReference", 0) not in (0, None), set_id

    send("variables", {"variablesReference": map_id["variablesReference"]})
    map_kids, _ = read_until(lambda m: m.get("command") == "variables" and m.get("success"))
    map_vars = {v.get("name"): v for v in (map_kids.get("body", {}).get("variables") or [])}
    assert str(map_vars.get("a", {}).get("value")) == "1", map_vars
    assert str(map_vars.get("b", {}).get("value")) == "2", map_vars

    send("variables", {"variablesReference": set_id["variablesReference"]})
    set_kids, _ = read_until(lambda m: m.get("command") == "variables" and m.get("success"))
    set_vals = sorted(
        str(v.get("value")) for v in (set_kids.get("body", {}).get("variables") or [])
    )
    assert set_vals == ["10", "20"], set_vals

    send("continue")
    read_until(lambda m: m.get("event") == "terminated" or (
        m.get("command") == "continue" and m.get("success")
    ))
    print("OK debug map/set expand")
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)
PY
