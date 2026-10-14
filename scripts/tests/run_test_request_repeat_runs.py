#!/usr/bin/env python3
"""
import os
Run an isolated repeat-run lane for tests/express/testRequest.vj.

This script is intentionally not executed by default Stage 9 turns. It exists so
the deferred GA stress lane has one exact command to run when a future user turn
explicitly authorizes repeat-run or stress evidence.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import time


DEFAULT_RUNS = 100
DEFAULT_COMMAND = (
    os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"),
    "run",
    "tests/express/testRequest.vj",
)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run one command repeatedly in isolated subprocesses."
    )
    parser.add_argument(
        "--runs",
        type=int,
        default=DEFAULT_RUNS,
        help=f"Number of isolated runs to execute (default: {DEFAULT_RUNS}).",
    )
    parser.add_argument(
        "--delay-seconds",
        type=float,
        default=0.0,
        help="Optional delay between runs.",
    )
    parser.add_argument(
        "command",
        nargs=argparse.REMAINDER,
        help="Command to run after `--`. Defaults to the canonical testRequest lane.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    command = tuple(args.command)
    if command and command[0] == "--":
        command = command[1:]
    if not command:
        command = DEFAULT_COMMAND

    if args.runs <= 0:
        print("error=--runs must be positive")
        return 2

    print(f"runs={args.runs}")
    print(f"command={' '.join(command)}")

    failures = 0
    started_at = time.time()
    for run_index in range(1, args.runs + 1):
        print(f"run={run_index}/{args.runs}")
        completed = subprocess.run(command, check=False)
        print(f"exit_code={completed.returncode}")
        if completed.returncode != 0:
            failures += 1
            print(f"first_failure_run={run_index}")
            break
        if args.delay_seconds > 0 and run_index != args.runs:
            time.sleep(args.delay_seconds)

    elapsed = time.time() - started_at
    print(f"elapsed_seconds={elapsed:.3f}")
    print(f"failures={failures}")
    if failures == 0:
        print("status=ALL_GREEN")
        return 0

    print("status=FAILED")
    return 1


if __name__ == "__main__":
    sys.exit(main())
