#!/usr/bin/env python3
"""
Lock the default maintainer benchmark lane to the canonical C++ build graph.

This Stage 9 check keeps the benchmark evidence collection lane tied to:
- the canonical `build.zig` `bench` graph
- the ReleaseFast C++ benchmark executables that graph owns
- the explicit `zig build bench` maintainer workflow

It prevents docs and wrappers from drifting toward legacy shell benchmark
launchers, script/dev-loop lanes, install helpers, or unrelated perf-lab
commands when describing the default maintainer benchmark path.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_step = b.step("bench",',
    'const bench_lexer_step = b.step("bench-lexer",',
    'const bench_parser_step = b.step("bench-parser",',
    'bench_step.dependOn(&run_bench_lexer.step);',
    'bench_step.dependOn(&run_bench_parser.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "benchmark:",
    "\t@$(ZIG) build bench",
    "check-release-default-benchmark:",
    "\t@python3 scripts/checks/release/check_release_default_benchmark_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Default Maintainer Benchmark Path",
    "Use `zig build bench` as the default maintainer benchmark path when collecting Stage 9 performance evidence from a source checkout.",
    "Treat this benchmark lane as the canonical ReleaseFast C++ benchmark graph in `build.zig`: it must stay on the `bench` step and the `bench-*` executables it owns instead of drifting onto `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, Express perf-lab scripts, repo-dev install helpers, or the script/dev execution lanes when describing the default maintainer evidence path.",
    "Use the narrower `zig build bench-parser` or other `bench-*` steps only when the claim is intentionally scoped to that owned sub-benchmark; do not silently replace the default maintainer benchmark lane with one subsystem-specific target.",
    "If a maintainer-facing document needs one concrete benchmark example, use `zig build bench` first so the default evidence lane stays tied to the same canonical C++ build graph that owns the benchmark executables.",
    "Run `make check-release-default-benchmark` after editing this section, the `build.zig` benchmark-step ownership, the default `benchmark` Makefile entrypoint, or maintainer-facing benchmark claims so the default evidence lane stays tied to the real canonical benchmark graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-default-benchmark` after editing default benchmark docs, the `build.zig` benchmark steps, the `benchmark` Makefile entrypoint, or maintainer-facing performance-evidence claims.",
    "- Treat `docs/project/RELEASE.md#default-maintainer-benchmark-path` as the canonical owner for the default maintainer benchmark lane: use `zig build bench` for Stage 9 performance evidence collection, and do not silently swap that lane to `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, Express perf-lab scripts, repo-dev install helpers, or the script/dev execution lanes.",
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

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing benchmark build anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile benchmark line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release benchmark line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing benchmark line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
