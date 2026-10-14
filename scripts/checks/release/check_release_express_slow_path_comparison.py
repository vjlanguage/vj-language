#!/usr/bin/env python3
"""
Focused Stage 9 checker for the Express/web slow-path comparison lane.

This proves the canonical `bench-express` owner can load the checked-in
`benchmark_express_cpp20.json` baseline and emit comparison-aware JSON for the
named router/profile-facing workloads instead of raw benchmark output only.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
BASELINE = REPO_ROOT / "benchmarks/benchmark_express_cpp20.json"
RELEASE_FILE = REPO_ROOT / "docs/project/RELEASE.md"
REQUIRED_BENCHMARKS = {
    "express/run_router_profile_matrix",
    "express/run_small_prod_app_cycle",
    "express/run_nested_router_error_cycle",
}
BLOCKING_BENCHMARKS = {
    "express/run_small_prod_app_cycle",
    "express/run_nested_router_error_cycle",
}
WATCHPOINT_BENCHMARKS = {
    "express/run_router_profile_matrix",
}
ORDER_LINE_PREFIX = "Current internal-only slow-path ordering:"
BLOCKERS_LINE = (
    "RC/GA-blocking workloads on this lane: "
    "`express/run_small_prod_app_cycle`, `express/run_nested_router_error_cycle`."
)
WATCHPOINT_LINE = (
    "Perf-lab-only watchpoint on this lane until a later public Express/web "
    "performance promotion: `express/run_router_profile_matrix`."
)
POLICY_LINE = (
    "Until a later public Express/web claim exists, only the RC/GA-blocking "
    "workloads above use this lane's regression status as release evidence; "
    "the router/profile watchpoint stays on internal-only follow-up even when "
    "it crosses the same local comparison threshold."
)


def main() -> int:
    if not BASELINE.is_file():
        print(f"missing baseline artifact: {BASELINE.relative_to(REPO_ROOT)}", file=sys.stderr)
        return 1

    provenance_check = subprocess.run(
        [
            sys.executable,
            "scripts/archive/refactor/archive_express_benchmark_baseline.py",
            "--check",
            "--require-current-host",
        ],
        cwd=REPO_ROOT,
        check=False,
    )
    if provenance_check.returncode != 0:
        print("Express slow-path comparison requires a same-host provenance-complete baseline", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage9-express-compare-") as tmpdir:
        output_path = Path(tmpdir) / "express_comparison.json"
        cmd = [
            "zig",
            "build",
            "bench-express",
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
            print(
                f"missing required Express comparison entries: {', '.join(missing)}",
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

        # Keep the recorded ordering tied to the owned comparison baseline so the
        # contract stays stable even when a single current run swaps the two
        # secondary lanes by a small margin.
        ordered_entries = sorted(
            (seen[name] for name in REQUIRED_BENCHMARKS),
            key=lambda entry: (
                float(entry.get("baseline_mean_ns") or 0.0),
                float(entry["mean_ns"]),
            ),
            reverse=True,
        )
        observed_order = " > ".join(entry["name"] for entry in ordered_entries)
        expected_release_line = f"{ORDER_LINE_PREFIX} `{observed_order}`."

        release_text = RELEASE_FILE.read_text(encoding="utf-8")
        if expected_release_line not in release_text:
            print(
                "release slow-path ordering is out of sync with the owned comparison lane",
                file=sys.stderr,
            )
            print(f"expected line: {expected_release_line}", file=sys.stderr)
            return 1

        for required_line in (BLOCKERS_LINE, WATCHPOINT_LINE, POLICY_LINE):
            if required_line not in release_text:
                print(
                    "release slow-path blocker/watchpoint policy is out of sync "
                    "with the owned comparison lane",
                    file=sys.stderr,
                )
                print(f"missing line: {required_line}", file=sys.stderr)
                return 1

        blocking_failures = []
        for name in sorted(BLOCKING_BENCHMARKS):
            entry = seen[name]
            if entry.get("status") not in ("ok", "improved"):
                blocking_failures.append(
                    f"{name}: RC/GA-blocking workload must stay green, got "
                    f"{entry.get('status')!r}"
                )

        if blocking_failures:
            for failure in blocking_failures:
                print(failure, file=sys.stderr)
            return 1

        watchpoint_summaries = [
            f"{name}={seen[name].get('status')}" for name in sorted(WATCHPOINT_BENCHMARKS)
        ]

    print(
        "Express/web slow-path comparison lane is wired, baseline-aware, "
        f"records current ordering: {observed_order}, RC/GA blockers stay green, "
        f"watchpoints: {', '.join(watchpoint_summaries)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
