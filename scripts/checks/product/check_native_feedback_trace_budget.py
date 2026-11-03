#!/usr/bin/env python3
"""Verify the native feedback ledger's hard storage bound.

This check deliberately distinguishes storage coverage from instrumentation
coverage.  The maintained component HTTP owner does not enable the retired
native feedback hook, so an ordinary run may produce zero runtime records.
Callers that have a feedback-instrumented producer can pass
``--require-runtime-events`` to turn that condition into a failure.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile


NATIVE_FEEDBACK_EVENTS = {
    "enter",
    "leave",
    "allocation",
    "callsite",
    "branch",
    "valueShape",
    "deopt",
    "asyncSuspend",
}


def runtime_feedback_records(records: list[dict]) -> list[dict]:
    """Return only records emitted by the native feedback owner."""
    return [record for record in records if record.get("event") in NATIVE_FEEDBACK_EVENTS]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"native feedback trace budget: FAIL: {message}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--fixture", type=Path, default=None)
    parser.add_argument("--max-bytes", type=int, default=16 * 1024 * 1024)
    parser.add_argument("--require-runtime-events", action="store_true")
    args = parser.parse_args()

    binary = args.binary.resolve()
    root = Path(__file__).resolve().parents[3]
    fixture = (args.fixture or root / "examples/demos/hello.vj").resolve()
    require(binary.is_file(), f"missing binary: {binary}")
    require(fixture.is_file(), f"missing fixture: {fixture}")
    require(args.max_bytes >= 4096, "budget must leave room for a record and marker")

    with tempfile.TemporaryDirectory(prefix="vj-native-feedback-budget-") as raw:
        ledger = Path(raw) / "feedback.jsonl"
        # Use valid JSON records for the pre-existing portion.  Zero-filled
        # files can make a writer appear bounded while being impossible to
        # parse, which hid regressions in the old check.
        seed = b'{"event":"seed","phase":"test"}\n'
        target = args.max_bytes - 600
        with ledger.open("wb") as output:
            while output.tell() + len(seed) <= target:
                output.write(seed)
        before = ledger.stat().st_size

        environment = {
            key: value
            for key, value in os.environ.items()
            if key in {"LANG", "LC_ALL", "PATH", "HOME", "TMPDIR", "SYSTEMROOT"}
        }
        environment.update(
            VJ_ARTIFACT_ROOT=str(binary.parent.parent),
            VJ_NATIVE_FEEDBACK_FILE=str(ledger),
        )
        result = subprocess.run(
            [str(binary), "run", "--no-env", str(fixture)],
            cwd=root,
            env=environment,
            capture_output=True,
            timeout=30,
            check=False,
        )
        require(result.returncode == 0, f"fixture exit={result.returncode}")

        payload = ledger.read_bytes()
        require(len(payload) <= args.max_bytes, f"ledger exceeded budget: {len(payload)} > {args.max_bytes}")
        require(len(payload) >= before, f"ledger shrank unexpectedly: {before} -> {len(payload)}")
        records = []
        for index, line in enumerate(payload.splitlines(), start=1):
            try:
                records.append(json.loads(line))
            except json.JSONDecodeError as error:
                raise SystemExit(f"native feedback trace budget: FAIL: invalid JSON line {index}: {error}")
        # A truncation marker proves only that the storage guard fired.  It is
        # never runtime feedback.  Restrict strict coverage to event names
        # emitted by the native feedback owner so arbitrary JSON markers cannot
        # manufacture instrumentation coverage.
        runtime_events = runtime_feedback_records(records)
        marker = any(record.get("event") == "trace.truncated" for record in records)
        if args.require_runtime_events:
            require(runtime_events, "feedback-instrumented run emitted no runtime events")

        status = "passed" if runtime_events else "passed-storage-only"
        print(json.dumps({
            "status": status,
            "ledgerBytes": len(payload),
            "hardMaxBytes": args.max_bytes,
            "growthBytes": len(payload) - before,
            "records": len(records),
            "runtimeEventsObserved": len(runtime_events),
            "truncationMarker": marker,
            "coverage": "runtime-and-storage" if runtime_events else "storage-only",
            "nodeComparisons": "not run",
            "performance": "unknown",
        }, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
