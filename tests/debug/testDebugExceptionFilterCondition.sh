#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP exception filter conditions gate exception stops.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJ="$VJ_ARTIFACT_ROOT/bin/vj"
FIXTURE="${ROOT}/tests/debug/debugExceptionBreakpointFixture.vj"

if [[ ! -x "$VJ" ]]; then
  echo "missing vj binary: $VJ" >&2
  exit 1
fi

python3 - "$VJ" "$FIXTURE" <<'PY'
import json, subprocess, sys, time

vj, fixture = sys.argv[1], sys.argv[2]

def run_with_condition(condition, expect_exception_stop):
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
            assert init.get("body", {}).get("supportsExceptionFilterOptions") is True, init
            filters = init.get("body", {}).get("exceptionBreakpointFilters", [])
            assert any(f.get("supportsCondition") for f in filters), filters
            read_until(lambda m: m.get("event") == "initialized")

        send("launch", {"program": fixture})
        read_until(lambda m: m.get("command") == "launch" and m.get("success"))

        send(
            "setExceptionBreakpoints",
            {
                "filters": ["uncaught"],
                "filterOptions": [{"filterId": "uncaught", "condition": condition}],
            },
        )
        read_until(lambda m: m.get("command") == "setExceptionBreakpoints" and m.get("success"))
        send("configurationDone")
        read_until(lambda m: m.get("command") == "configurationDone" and m.get("success"))

        saw_exception = False
        for _ in range(16):
            msg, _ = read_until(lambda m: m.get("event") in ("stopped", "terminated"))
            if msg.get("event") == "terminated":
                break
            if msg.get("body", {}).get("reason") == "exception":
                saw_exception = True
                break
            # Do not wait for the continue response separately: a fast
            # exception/terminated event can arrive first and would be dropped.
            send("continue")

        assert saw_exception is expect_exception_stop, (
            condition,
            expect_exception_stop,
            saw_exception,
        )
    finally:
        try:
            send("disconnect")
            proc.stdin.close()
        except Exception:
            pass
        proc.kill()
        proc.wait(timeout=5)


run_with_condition("1 == 1", True)
run_with_condition("1 == 0", False)
print("OK debug exception filter conditions")
PY
