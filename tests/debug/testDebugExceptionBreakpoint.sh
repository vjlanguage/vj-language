#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify DAP exception breakpoints stop on throw (uncaught + all/caught).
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

def open_session():
    proc = subprocess.Popen(
        [vj, "debug", fixture],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        bufsize=1,
    )
    state = {"seq": 0}

    def send(command, args=None):
        state["seq"] += 1
        msg = {"seq": state["seq"], "type": "request", "command": command}
        if args is not None:
            msg["arguments"] = args
        proc.stdin.write(json.dumps(msg) + "\n")
        proc.stdin.flush()
        return state["seq"]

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

    def close():
        try:
            send("disconnect")
            proc.stdin.close()
        except Exception:
            pass
        proc.kill()
        proc.wait(timeout=5)

    return proc, send, read_until, close


def run_to_exception(filters, expect_text_substr):
    proc, send, read_until, close = open_session()
    try:
        send("initialize", {"adapterID": "vj"})
        read_until(lambda m: m.get("type") == "event" and m.get("event") == "initialized")

        send("launch", {"program": fixture})
        read_until(
            lambda m: m.get("type") == "response"
            and m.get("command") == "launch"
            and m.get("success")
        )

        send("setExceptionBreakpoints", {"filters": filters})
        exc_resp, _ = read_until(
            lambda m: m.get("type") == "response"
            and m.get("command") == "setExceptionBreakpoints"
        )
        assert exc_resp.get("success"), exc_resp

        send("configurationDone")
        stopped = None
        for _ in range(12):
            msg, _ = read_until(
                lambda m: m.get("type") == "event"
                and m.get("event") in ("stopped", "terminated")
            )
            if msg.get("event") == "terminated":
                raise AssertionError(f"terminated before exception stop; filters={filters}")
            reason = msg.get("body", {}).get("reason")
            if reason == "exception":
                stopped = msg
                break
            send("continue")
            read_until(
                lambda m: m.get("type") == "response" and m.get("command") == "continue"
            )

        assert stopped is not None, f"missing exception stop for filters={filters}"
        text = stopped.get("body", {}).get("text", "")
        assert expect_text_substr in text, (filters, stopped)
        return send, read_until, close
    except Exception:
        close()
        raise


# Default uncaught filter: ignore caughtPath, stop on willThrow's boom.
send, read_until, close = run_to_exception(["uncaught"], "boom")
close()

# "all" stops on the earlier caught throw.
send, read_until, close = run_to_exception(["all"], "caught-boom")
# Continue must pause again on the later uncaught throw (not silently finish).
send("continue")
read_until(lambda m: m.get("type") == "response" and m.get("command") == "continue")
second = None
for _ in range(8):
    msg, _ = read_until(
        lambda m: m.get("type") == "event" and m.get("event") in ("stopped", "terminated")
    )
    if msg.get("event") == "terminated":
        raise AssertionError(f"terminated before second exception stop; msg={msg}")
    if msg.get("body", {}).get("reason") == "exception":
        second = msg
        break
    send("continue")
    read_until(lambda m: m.get("type") == "response" and m.get("command") == "continue")
assert second is not None, "missing second exception stop after continue"
assert "boom" in second.get("body", {}).get("text", ""), second
close()

print("OK debug exception breakpoint")
PY
