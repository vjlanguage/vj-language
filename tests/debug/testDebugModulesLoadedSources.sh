#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP modules + loadedSources list VM-loaded BCModules.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugSetVariableFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

BP_LINE=6

python3 - "$VJ" "$FIXTURE" "$BP_LINE" <<'PY'
import json, os, subprocess, sys, time

vj, fixture, bp_line = sys.argv[1], sys.argv[2], int(sys.argv[3])
fixture_abs = os.path.abspath(fixture)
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
        body = init.get("body", {})
        assert body.get("supportsModulesRequest") is True, init
        assert body.get("supportsLoadedSourcesRequest") is True, init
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
        if msg.get("body", {}).get("reason") in ("breakpoint", "entry"):
            break
        send("continue")
        read_until(lambda m: m.get("command") == "continue")
    else:
        raise AssertionError("missing stop")

    send("modules")
    mods, _ = read_until(lambda m: m.get("command") == "modules")
    assert mods.get("success"), mods
    modules = mods.get("body", {}).get("modules", [])
    assert len(modules) >= 1, modules
    assert any(m.get("name") for m in modules), modules
    assert any(
        isinstance(m.get("path"), str)
        and (
            os.path.samefile(m["path"], fixture_abs)
            if os.path.exists(m["path"])
            else os.path.basename(m["path"]) == os.path.basename(fixture_abs)
            or m["path"].endswith(os.path.basename(fixture_abs))
        )
        for m in modules
    ), modules

    send("loadedSources")
    srcs, _ = read_until(lambda m: m.get("command") == "loadedSources")
    assert srcs.get("success"), srcs
    sources = srcs.get("body", {}).get("sources", [])
    assert len(sources) >= 1, sources
    assert any(
        isinstance(s.get("path"), str)
        and (
            os.path.samefile(s["path"], fixture_abs)
            if os.path.exists(s["path"])
            else s["path"].endswith(os.path.basename(fixture_abs))
        )
        for s in sources
    ), sources
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug modules/loadedSources")
PY
