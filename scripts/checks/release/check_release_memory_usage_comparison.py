#!/usr/bin/env python3
"""
Focused Stage 9 checker for the memory-usage baseline-comparison lane.

This proves the canonical `bench-memory` owner can load the checked-in
`benchmark_memory_cpp20.json` baseline and emit RSS-delta comparison results
for the named Stage 9 memory workloads instead of raw benchmark output with no
baseline-aware status.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
BASELINE = REPO_ROOT / "benchmarks/benchmark_memory_cpp20.json"
REQUIRED_BENCHMARKS = {
    "large(64KB)",
    "mixed(8B-64KB)",
    "frag(interleaved-32B)",
}


def main() -> int:
    if not BASELINE.is_file():
        print(f"missing baseline artifact: {BASELINE.relative_to(REPO_ROOT)}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage9-memory-compare-") as tmpdir:
        output_path = Path(tmpdir) / "memory_comparison.json"
        cmd = [
            "zig",
            "build",
            "-Dmimalloc=true",
            "bench-memory",
            "--",
            "-i",
            "5",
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
            print(f"missing required memory comparison entries: {', '.join(missing)}", file=sys.stderr)
            return 1

        failures = []
        for name in sorted(REQUIRED_BENCHMARKS):
            entry = seen[name]
            status = entry.get("status")
            baseline_rss = entry.get("baseline_rss_delta_bytes")
            current_rss = entry.get("rss_delta_bytes")
            if status in (None, "no_baseline"):
                failures.append(f"{name}: expected baseline-aware status, got {status!r}")
            if not isinstance(baseline_rss, int) or baseline_rss <= 0:
                failures.append(f"{name}: missing positive baseline_rss_delta_bytes")
            if not isinstance(current_rss, int) or current_rss < 0:
                failures.append(f"{name}: missing non-negative rss_delta_bytes")

        if failures:
            for failure in failures:
                print(failure, file=sys.stderr)
            return 1

    print("memory-usage comparison lane is wired and emits baseline-aware RSS results")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
