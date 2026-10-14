#!/usr/bin/env python3
"""
Lock the first published Stage 9 runtime startup baseline target to the
canonical runtime benchmark lane.

This check keeps the runtime startup baseline tied to:
- the canonical `build.zig` `bench-runtime` step
- the thin `Makefile` `bench-runtime` convenience wrapper
- the checked-in `benchmarks/benchmark_runtime_startup_cpp20.json` bootstrap
  baseline artifact
- the current 5% regression threshold already used for Stage 9 performance
  policy
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_runtime_step = b.step("bench-runtime",',
    '.file = b.path("benchmarks/runtime_bench.cpp"),',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-runtime:",
    "\t@$(ZIG) build bench-runtime",
    "check-release-runtime-startup-baseline:",
    "\t@python3 scripts/checks/release/check_release_runtime_startup_baseline_policy.py",
    "check-release-runtime-startup-comparison:",
    "\t@python3 scripts/checks/release/check_release_runtime_startup_comparison.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Runtime Startup Baseline Target",
    "For Stage 9, the first published startup-overhead baseline target is the canonical `zig build bench-runtime` lane.",
    "Treat this as the canonical startup-overhead owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-runtime` C++ benchmark path, and the checked-in `benchmarks/benchmark_runtime_startup_cpp20.json` snapshot is the bootstrap baseline artifact for startup-latency comparisons on the runtime-core bootstrap workload that initializes and tears down `GenGC`, `FastAllocator`, and `ShapeRegistry` in the owned runtime lane.",
    "The Stage 9 startup-overhead target is conservative on purpose: when maintainers refresh this lane on the same host class, `Runtime core bootstrap` should not regress by more than 5% in mean startup latency from the checked-in baseline before RC/GA evidence is claimed.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `benchmarks/baseline.json`, `benchmarks/benchmark_cpp20.json`, ad-hoc shell timing, or startup anecdotes outside `benchmarks/runtime_bench.cpp` for this startup-overhead owner; those may remain maintainer aids, but they do not publish the Stage 9 startup-overhead target unless the same change updates this section, the convenience entrypoint, and the focused checker together.",
    "Use `make bench-runtime` only as a thin convenience wrapper around `zig build bench-runtime`; the build step itself remains the owner, and public startup-overhead wording must point at that owned lane plus the checked-in runtime startup baseline artifact instead of a secondary shell harness.",
    "Run `make check-release-runtime-startup-baseline` after editing this section, `build.zig` runtime benchmark ownership, `Makefile`'s `bench-runtime` entrypoint, or startup-overhead wording so the published baseline target stays tied to one canonical benchmark lane.",
    "When maintainers need a current C++20 migration comparison instead of the bootstrap target alone, use the same owned runtime lane with `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`; this keeps the comparison on the canonical C++ benchmark owner instead of drifting onto shell timing or a secondary harness.",
    "Run `make check-release-runtime-startup-comparison` after editing `benchmarks/runtime_bench.cpp`, the runtime startup baseline artifact, or startup-overhead comparison wording so the owned runtime lane still emits baseline-aware comparison results for the published `Runtime core bootstrap` claim.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-runtime-startup-baseline` after editing startup-overhead baseline docs, `build.zig` runtime benchmark ownership, the `Makefile` `bench-runtime` entrypoint, or startup benchmark wording.",
    "- Treat `docs/project/RELEASE.md#runtime-startup-baseline-target` as the canonical owner for the first published Stage 9 startup-overhead baseline target: use `zig build bench-runtime` as the owned runtime lane, keep `benchmarks/benchmark_runtime_startup_cpp20.json` as the bootstrap baseline artifact, and keep the Stage 9 guard at no worse than a 5% regression in the named startup workload's mean latency until archived release evidence replaces it.",
    "- Run `make check-release-runtime-startup-comparison` after editing `benchmarks/runtime_bench.cpp`, `benchmarks/benchmark_runtime_startup_cpp20.json`, or startup-overhead comparison wording.",
    "- Treat `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json` as the canonical Stage 9 startup-overhead comparison lane when a current C++20 migration comparison is needed for the published startup claim; do not swap that comparison to shell timing or a secondary benchmark harness.",
)

REQUIRED_METRIC_LINES: tuple[str, ...] = (
    "Performance regressions are flagged when throughput decreases by more than **5%** from baseline.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    performance_metrics_text = (repo_root / "docs/guides/performance-metrics.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig runtime-startup anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile runtime-startup line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release runtime-startup line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing runtime-startup line: {line}")

    for line in REQUIRED_METRIC_LINES:
        print(f"required_metrics={line}")
        if line not in performance_metrics_text:
            failures.append(f"missing performance-metrics runtime-startup anchor: {line}")

    startup_baseline_path = repo_root / "benchmarks/benchmark_runtime_startup_cpp20.json"
    print(f"required_file={startup_baseline_path.relative_to(repo_root)}")
    if not startup_baseline_path.is_file():
        failures.append("missing runtime startup baseline artifact: benchmarks/benchmark_runtime_startup_cpp20.json")
    else:
        startup_baseline_text = startup_baseline_path.read_text(encoding="utf-8", errors="ignore")
        for needle in (
            '"name": "Runtime Startup Benchmarks"',
            '"name": "Runtime core bootstrap"',
            '"mean_ns":',
            '"baseline_mean_ns": 0.00',
        ):
            print(f"required_runtime_startup_baseline={needle}")
            if needle not in startup_baseline_text:
                failures.append(f"missing runtime startup baseline entry: {needle}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
