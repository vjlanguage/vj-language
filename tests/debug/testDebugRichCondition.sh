#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify richer DAP breakpoint conditions: strings, && / ||, ident==ident.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugRichConditionFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

# 1-based line of `let probe = x;`
BP_LINE=9

python3 - "$VJ" "$FIXTURE" "$BP_LINE" <<'PY'
import json, subprocess, sys, time

vj, fixture, bp_line = sys.argv[1], sys.argv[2], int(sys.argv[3])

def run_with_condition(condition, expect_stop):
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
        nonlocal seq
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
                raise AssertionError(
                    f"closed early; cond={condition!r} stderr={err!r} events={events!r}"
                )
            msg = json.loads(line)
            events.append(msg)
            if predicate(msg):
                return msg, events
        raise AssertionError(f"timeout; cond={condition!r} events={events!r}")

    try:
        send("initialize", {"adapterID": "vj"})
        read_until(lambda m: m.get("event") == "initialized")
        send("launch", {"program": fixture})
        read_until(lambda m: m.get("command") == "launch" and m.get("success"))
        send(
            "setBreakpoints",
            {
                "source": {"path": fixture},
                "breakpoints": [{"line": bp_line, "condition": condition}],
            },
        )
        read_until(lambda m: m.get("command") == "setBreakpoints" and m.get("success"))
        send("configurationDone")

        saw_bp = False
        for _ in range(16):
            msg, _ = read_until(
                lambda m: m.get("event") in ("stopped", "terminated")
            )
            if msg.get("event") == "terminated":
                break
            reason = msg.get("body", {}).get("reason")
            if reason == "breakpoint":
                saw_bp = True
                break
            send("continue")
            read_until(lambda m: m.get("command") == "continue")

        if expect_stop and not saw_bp:
            raise AssertionError(f"expected breakpoint for {condition!r}")
        if not expect_stop and saw_bp:
            raise AssertionError(f"did not expect breakpoint for {condition!r}")
    finally:
        try:
            send("disconnect")
            proc.stdin.close()
        except Exception:
            pass
        proc.kill()
        proc.wait(timeout=5)

# True when probe line is hit: x==1, label=="ready", ready==true
run_with_condition('x == 1 && label == "ready"', True)
run_with_condition("x == 1 && ready", True)
run_with_condition('label == "before" || ready', True)
run_with_condition('x == 0 || label == "missing"', False)
run_with_condition('!(x == 1)', False)

print("OK debug rich condition")
PY
