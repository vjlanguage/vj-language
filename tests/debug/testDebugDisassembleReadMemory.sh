#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP disassemble + readMemory against bytecode m{module}:{offset} refs.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugInstructionBreakpointFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

python3 - "$VJ" "$FIXTURE" <<'PY'
import base64, json, subprocess, sys, time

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
        assert init.get("body", {}).get("supportsDisassembleRequest") is True, init
        assert init.get("body", {}).get("supportsReadMemoryRequest") is True, init
        read_until(lambda m: m.get("event") == "initialized")

    send("launch", {"program": fixture})
    read_until(lambda m: m.get("command") == "launch" and m.get("success"))
    send("setFunctionBreakpoints", {"breakpoints": [{"name": "helper"}]})
    read_until(lambda m: m.get("command") == "setFunctionBreakpoints" and m.get("success"))
    send("configurationDone")

    iref = None
    for _ in range(12):
        msg, _ = read_until(lambda m: m.get("event") in ("stopped", "terminated"))
        if msg.get("event") == "terminated":
            raise AssertionError("terminated before helper")
        if msg.get("body", {}).get("reason") != "breakpoint":
            send("continue")
            continue
        send("stackTrace", {"threadId": 1})
        stack, _ = read_until(lambda m: m.get("command") == "stackTrace")
        frames = stack.get("body", {}).get("stackFrames", [])
        assert frames, stack
        top = frames[0]
        if top.get("name") == "helper" or "helper" in str(top.get("name", "")):
            iref = top.get("instructionPointerReference")
            if iref:
                break
        send("continue")
    else:
        raise AssertionError("missing helper frame with instructionPointerReference")

    assert iref and iref.startswith("m") and ":" in iref, iref

    send(
        "disassemble",
        {
            "memoryReference": iref,
            "instructionOffset": 0,
            "instructionCount": 4,
        },
    )
    dis, _ = read_until(lambda m: m.get("command") == "disassemble")
    assert dis.get("success"), dis
    instructions = dis.get("body", {}).get("instructions", [])
    assert len(instructions) >= 1, dis
    assert instructions[0].get("address", "").startswith("m"), instructions[0]
    assert instructions[0].get("instruction"), instructions[0]
    assert instructions[0].get("instructionBytes"), instructions[0]

    send("readMemory", {"memoryReference": iref, "offset": 0, "count": 8})
    mem, _ = read_until(lambda m: m.get("command") == "readMemory")
    assert mem.get("success"), mem
    data = mem.get("body", {}).get("data", "")
    raw = base64.b64decode(data)
    assert len(raw) >= 1, mem
    # First disassembled instruction bytes should match the memory read prefix.
    hex_bytes = instructions[0]["instructionBytes"]
    expected = bytes.fromhex(hex_bytes)
    assert raw[: len(expected)] == expected, (raw.hex(), hex_bytes)
finally:
    try:
        send("disconnect")
        proc.stdin.close()
    except Exception:
        pass
    proc.kill()
    proc.wait(timeout=5)

print("OK debug disassemble/readMemory")
PY
