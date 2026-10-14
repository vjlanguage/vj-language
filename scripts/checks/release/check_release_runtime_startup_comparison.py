#!/usr/bin/env python3
"""
Focused Stage 9 checker for the runtime-startup baseline-comparison lane.

This proves the canonical `bench-runtime` owner can load the checked-in
`benchmark_runtime_startup_cpp20.json` baseline and emit comparison-aware JSON
for the startup-overhead claim instead of a raw benchmark with no baseline
status.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
BASELINE = REPO_ROOT / "benchmarks/benchmark_runtime_startup_cpp20.json"
REQUIRED_BENCHMARK = "Runtime core bootstrap"


def main() -> int:
    if not BASELINE.is_file():
        print(f"missing baseline artifact: {BASELINE.relative_to(REPO_ROOT)}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage9-runtime-startup-compare-") as tmpdir:
        output_path = Path(tmpdir) / "runtime_startup_comparison.json"
        cmd = [
            "zig",
            "build",
            "bench-runtime",
            "--",
            "--startup",
            "-i",
            "1000",
            "-q",
            "-f",
            "json",
            "-o",
            str(output_path),
            "--baseline",
            str(BASELINE),
        ]
        subprocess.run(cmd, cwd=REPO_ROOT, check=True)

        payload = json.loads(output_path.read_text(encoding="utf-8"))
        benchmarks = payload.get("benchmarks")
        if not isinstance(benchmarks, list):
            print("benchmark comparison output is missing the 'benchmarks' array", file=sys.stderr)
            return 1

        entry = None
        for candidate in benchmarks:
            if isinstance(candidate, dict) and candidate.get("name") == REQUIRED_BENCHMARK:
                entry = candidate
                break

        if entry is None:
            print(
                f"missing required runtime startup comparison entry: {REQUIRED_BENCHMARK}",
                file=sys.stderr,
            )
            return 1

        failures: list[str] = []
        status = entry.get("status")
        baseline_mean = entry.get("baseline_mean_ns")
        if status in (None, "no_baseline"):
            failures.append(f"{REQUIRED_BENCHMARK}: expected baseline-aware status, got {status!r}")
        if not isinstance(baseline_mean, (int, float)) or baseline_mean <= 0:
            failures.append(f"{REQUIRED_BENCHMARK}: missing positive baseline_mean_ns")

        if failures:
            for failure in failures:
                print(failure, file=sys.stderr)
            return 1

    print("runtime startup comparison lane is wired and emits baseline-aware results")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
