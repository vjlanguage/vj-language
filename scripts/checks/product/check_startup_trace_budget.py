#!/usr/bin/env python3
"""Verify the shared startup-trace byte budget on an ordinary VJ worker run."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import subprocess
import tempfile
import time


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"startup trace budget: FAIL: {message}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--seed", type=Path, default=Path("vjblog/data/vjblog.db"))
    parser.add_argument("--max-bytes", type=int, default=65536)
    parser.add_argument("--duration", type=float, default=5.0)
    args = parser.parse_args()
    binary = args.binary.resolve()
    seed = args.seed.resolve()
    require(binary.is_file(), f"missing binary: {binary}")
    require(seed.is_file(), f"missing worker database seed: {seed}")
    require(args.max_bytes > 0 and args.duration > 0, "budget and duration must be positive")

    with tempfile.TemporaryDirectory(prefix="vj-startup-trace-budget-") as raw:
        root = Path(raw)
        runtime = root / "runtime"
        (runtime / "data").mkdir(parents=True)
        shutil.copyfile(seed, runtime / "data" / "vjblog.db")
        trace = root / "trace.jsonl"
        environment = {
            key: value for key, value in os.environ.items()
            if key in {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL", "SYSTEMROOT"}
        }
        environment.update({
            "VJ_ARTIFACT_ROOT": str(binary.parent.parent),
            "VJBLOG_ROOT": str(runtime),
            "VJBLOG_WORKER_INTERVAL_MS": "1",
            # Exercise the highest-cardinality diagnostic path as part of the
            # budget gate.  Verbose admission/lowering events must remain
            # bounded by the same process-wide byte/event contract; otherwise
            # a stale diagnostic setting can recreate the historical disk
            # growth in a long-lived worker.
            "VJ_STARTUP_TRACE_VERBOSE": "1",
            "VJ_STARTUP_TRACE_FILE": str(trace),
            "VJ_STARTUP_TRACE_MAX_BYTES": str(args.max_bytes),
            "VJ_STARTUP_TRACE_MAX_EVENTS": "100000",
        })
        command = [str(binary), "run", "--no-env", "vjblog/worker.vj"]
        process = subprocess.Popen(
            command, cwd=Path(__file__).resolve().parents[3], env=environment,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True,
        )
        try:
            time.sleep(args.duration)
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGTERM)
            try:
                stdout, stderr = process.communicate(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                stdout, stderr = process.communicate()
        require(process.returncode == 0, f"worker exit={process.returncode}: {stderr.decode(errors='replace')}")
        require(trace.is_file(), "worker did not produce a trace")
        payload = trace.read_bytes()
        require(len(payload) <= args.max_bytes,
                f"trace exceeded budget: {len(payload)} > {args.max_bytes}")
        lines = payload.splitlines()
        require(lines, "trace is empty")
        repeat_records = 0
        repeated_events = 0
        for index, line in enumerate(lines, 1):
            try:
                record = json.loads(line)
            except json.JSONDecodeError as error:
                raise SystemExit(f"startup trace budget: FAIL: invalid JSON line {index}: {error}")
            require(isinstance(record, dict) and record.get("schema") == "vj.startup.v1",
                    f"line {index} is not a VJ startup record")
            if record.get("kind") == "repeat":
                repeat_records += 1
                repeated_events += int(record.get("count", 0))
        print(json.dumps({
            "status": "passed",
            "command": command,
            "maxBytes": args.max_bytes,
            "traceBytes": len(payload),
            "traceRecords": len(lines),
            "repeatRecords": repeat_records,
            "repeatedEvents": repeated_events,
            "workerStdoutBytes": len(stdout),
            "workerStderrBytes": len(stderr),
            "nodeComparisons": "not run",
            "performance": "unknown",
        }, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
