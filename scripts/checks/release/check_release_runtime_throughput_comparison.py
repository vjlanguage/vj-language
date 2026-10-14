#!/usr/bin/env python3
"""
Focused Stage 9 checker for the runtime-throughput baseline-comparison lane.

This proves the canonical `bench-runtime` owner can load the checked-in
`benchmark_runtime_cpp20.json` baseline and emit comparison-aware JSON instead
of raw benchmark output with no baseline status.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
BASELINE = REPO_ROOT / "benchmarks/benchmark_runtime_cpp20.json"
REQUIRED_BENCHMARKS = {
    "Nursery allocation (64 bytes)",
    "Small alloc (32 bytes)",
    "Property lookup",
    "Push/Pop throughput",
}


def main() -> int:
    if not BASELINE.is_file():
        print(f"missing baseline artifact: {BASELINE.relative_to(REPO_ROOT)}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage9-runtime-compare-") as tmpdir:
        output_path = Path(tmpdir) / "runtime_comparison.json"
        cmd = [
            "zig",
            "build",
            "bench-runtime",
            "--",
            "--throughput",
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

        seen = {}
        for entry in benchmarks:
            if isinstance(entry, dict) and "name" in entry:
                seen[entry["name"]] = entry

        missing = sorted(name for name in REQUIRED_BENCHMARKS if name not in seen)
        if missing:
            print(
                f"missing required runtime comparison entries: {', '.join(missing)}",
                file=sys.stderr,
            )
            return 1

        failures = []
        for name in sorted(REQUIRED_BENCHMARKS):
            entry = seen[name]
            status = entry.get("status")
            baseline_mean = entry.get("baseline_mean_ns")
            if status in (None, "no_baseline"):
                failures.append(f"{name}: expected baseline-aware status, got {status!r}")
            if not isinstance(baseline_mean, (int, float)) or baseline_mean <= 0:
                failures.append(f"{name}: missing positive baseline_mean_ns")

        if failures:
            for failure in failures:
                print(failure, file=sys.stderr)
            return 1

    print("runtime throughput comparison lane is wired and emits baseline-aware results")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
