#!/usr/bin/env python3
"""
Lock the first published Stage 9 memory-usage baseline target to the
canonical memory benchmark lane.

This check keeps the memory-usage baseline tied to:
- the canonical `build/benchmarks.zig` `bench-memory` step
- the thin `Makefile` `bench-memory` convenience wrapper
- the checked-in `benchmarks/benchmark_memory_cpp20.json` bootstrap baseline
  artifact
- the current 5% regression threshold for named memory/RSS workloads
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_memory_step = b.step("bench-memory",',
    '"benchmarks/bench_memory.cpp",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-memory:",
    "\t@$(ZIG) build bench-memory",
    "check-release-memory-usage-baseline:",
    "\t@python3 scripts/checks/release/check_release_memory_usage_baseline_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Memory Usage Baseline Target",
    "For Stage 9, the first published memory-usage baseline target is the canonical `zig build -Dmimalloc=true bench-memory` lane.",
    "Treat this as the canonical memory-usage owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-memory` C++ benchmark path backed by `benchmarks/bench_memory.cpp`, runs with `-Dmimalloc=true` to match the checked-in baseline allocator, and the checked-in `benchmarks/benchmark_memory_cpp20.json` snapshot is the bootstrap baseline artifact for allocator-throughput and workload-end RSS comparisons on representative allocator workloads.",
    "The Stage 9 memory-usage target is conservative on purpose: when maintainers refresh this lane on the same host class, `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` should not regress by more than 5% in workload-end RSS delta from the checked-in baseline before RC/GA evidence is claimed.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `benchmarks/baseline.json`, `benchmarks/benchmark_cpp20.json`, ad-hoc shell timing, or allocator anecdotes outside `benchmarks/bench_memory.cpp` for this memory-usage owner; those may remain maintainer aids, but they do not publish the Stage 9 memory-usage target unless the same change updates this section, the convenience entrypoint, and the focused checker together.",
    "Use `make bench-memory` only as a thin convenience wrapper around `zig build -Dmimalloc=true bench-memory`; the build step itself remains the owner, and public memory-usage wording must point at that owned lane plus the checked-in memory baseline artifact instead of a secondary shell harness.",
    "Run `make check-release-memory-usage-baseline` after editing this section, `build.zig` memory benchmark ownership, `Makefile`'s `bench-memory` entrypoint, or memory-usage wording so the published baseline target stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-memory-usage-baseline` after editing memory-usage baseline docs, `build.zig` memory benchmark ownership, the `Makefile` `bench-memory` entrypoint, or allocator/RSS benchmark wording.",
    "- Treat `docs/project/RELEASE.md#memory-usage-baseline-target` as the canonical owner for the first published Stage 9 memory-usage baseline target: use `zig build -Dmimalloc=true bench-memory` as the owned allocator/RSS lane so it matches the checked-in baseline allocator, keep `benchmarks/benchmark_memory_cpp20.json` as the bootstrap baseline artifact, and keep the Stage 9 guard at no worse than a 5% regression in workload-end RSS delta on the named memory workloads until archived release evidence replaces it.",
)

REQUIRED_METRIC_LINES: tuple[str, ...] = (
    "Performance regressions are flagged when throughput decreases by more than **5%** from baseline.",
    "Memory-usage regressions are flagged when workload-end RSS increases by more than **5%** from baseline on the named memory benchmark workloads.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build/benchmarks.zig").read_text(encoding="utf-8", errors="ignore")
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
            failures.append(f"missing build/benchmarks.zig memory baseline anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile memory baseline line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release memory baseline line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing memory baseline line: {line}")

    for line in REQUIRED_METRIC_LINES:
        print(f"required_metrics={line}")
        if line not in performance_metrics_text:
            failures.append(f"missing performance-metrics memory baseline anchor: {line}")

    memory_baseline_path = repo_root / "benchmarks/benchmark_memory_cpp20.json"
    print(f"required_file={memory_baseline_path.relative_to(repo_root)}")
    if not memory_baseline_path.is_file():
        failures.append("missing memory baseline artifact: benchmarks/benchmark_memory_cpp20.json")
    else:
        memory_baseline_text = memory_baseline_path.read_text(encoding="utf-8", errors="ignore")
        for needle in (
            '"name": "Memory Usage Benchmarks"',
            '"command": "zig build -Dmimalloc=true bench-memory"',
            '"name": "large(64KB)"',
            '"name": "mixed(8B-64KB)"',
            '"name": "frag(interleaved-32B)"',
            '"rss_delta_bytes":',
        ):
            print(f"required_memory_baseline={needle}")
            if needle not in memory_baseline_text:
                failures.append(f"missing memory baseline entry: {needle}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
