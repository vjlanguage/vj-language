#!/usr/bin/env python3
"""
Lock the first published Stage 9 compile-latency baseline target to the
canonical parser/front-end benchmark lane.

This check keeps the compile-latency baseline tied to:
- the canonical `build.zig` `bench-parser` step
- the thin `Makefile` `bench-parser` convenience wrapper
- the checked-in `benchmarks/benchmark_parser_cpp20.json` bootstrap baseline
  artifact
- the current 5% parser/front-end regression threshold already used for local
  benchmark comparisons
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_parser_step = b.step("bench-parser",',
    '"benchmarks/bench_parser.cpp",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-parser:",
    "\t@$(ZIG) build bench-parser",
    "check-release-compile-latency-baseline:",
    "\t@python3 scripts/checks/release/check_release_compile_latency_baseline_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Compile Latency Baseline Target",
    "For Stage 9, the first published compile-latency baseline target is the parser/front-end lane owned by `zig build bench-parser`.",
    "Treat this as the canonical compile-latency owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-parser` C++ benchmark path, and the checked-in `benchmarks/benchmark_parser_cpp20.json` snapshot is the bootstrap baseline artifact for parser/front-end latency and throughput comparisons.",
    "The Stage 9 compile-latency target is conservative on purpose: when maintainers refresh this lane on the same host class, `parser/1000_declarations` and `parser/500_calls` should not regress by more than 5% from the checked-in baseline in either mean latency or throughput before RC/GA evidence is claimed.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, ad-hoc shell timing, `benchmarks/baseline.json`, lexer-only benchmark snapshots, or whole-product anecdotes for this compile-latency owner; those may remain maintainer aids, but they do not publish the Stage 9 compile-latency target unless the same change updates this section, the convenience entrypoint, and the focused checker together.",
    "Use `make bench-parser` only as a thin convenience wrapper around `zig build bench-parser`; the build step itself remains the owner, and public compile-latency wording must point at that owned lane plus the checked-in parser baseline artifact instead of a secondary shell harness.",
    "Run `make check-release-compile-latency-baseline` after editing this section, `build.zig` parser benchmark ownership, `Makefile`'s `bench-parser` entrypoint, or parser/front-end compile-latency wording so the published baseline target stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-compile-latency-baseline` after editing compile-latency baseline docs, `build.zig` parser benchmark ownership, the `Makefile` `bench-parser` entrypoint, or parser/front-end benchmark wording.",
    "- Treat `docs/project/RELEASE.md#compile-latency-baseline-target` as the canonical owner for the first published Stage 9 compile-latency baseline target: use `zig build bench-parser` as the owned parser/front-end lane, keep `benchmarks/benchmark_parser_cpp20.json` as the bootstrap baseline artifact, and keep the Stage 9 guard at no worse than a 5% regression on the named parser baseline workloads until archived release evidence replaces it.",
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
            failures.append(f"missing build.zig compile-latency anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile compile-latency line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release compile-latency line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing compile-latency line: {line}")

    for line in REQUIRED_METRIC_LINES:
        print(f"required_metrics={line}")
        if line not in performance_metrics_text:
            failures.append(f"missing performance-metrics compile-latency anchor: {line}")

    parser_baseline_path = repo_root / "benchmarks/benchmark_parser_cpp20.json"
    print(f"required_file={parser_baseline_path.relative_to(repo_root)}")
    if not parser_baseline_path.is_file():
        failures.append("missing parser baseline artifact: benchmarks/benchmark_parser_cpp20.json")
    else:
        parser_baseline_text = parser_baseline_path.read_text(encoding="utf-8", errors="ignore")
        for needle in (
            '"name": "Parser Performance Benchmarks"',
            '"name": "parser/1000_declarations"',
            '"name": "parser/500_calls"',
        ):
            print(f"required_parser_baseline={needle}")
            if needle not in parser_baseline_text:
                failures.append(f"missing parser baseline entry: {needle}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
