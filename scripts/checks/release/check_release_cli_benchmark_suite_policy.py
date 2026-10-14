#!/usr/bin/env python3
"""
Lock the representative CLI benchmark suite to one canonical benchmark lane.

This Stage 9 check keeps the CLI-facing benchmark suite tied to:
- the canonical `build.zig` `bench-cli` step
- the ReleaseFast lexer/parser benchmark core behind `benchmarks/bench_cli.cpp`
- the default `zig build bench` benchmark graph rather than shell wrappers
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_cli_exe = b.addExecutable(.{',
    '.name = "bench_cli",',
    '"benchmarks/bench_cli.cpp",',
    'run_bench_cli.addFileArg(b.path("examples/tutorial/01HelloWorld.vj"));',
    'run_bench_cli.addFileArg(b.path("examples/tutorial/13BasicModuleImportSmoke.vj"));',
    'run_bench_cli.addFileArg(b.path("benchmarks/fixtures/largeFile.vj"));',
    'const bench_cli_step = b.step("bench-cli",',
    'bench_cli_step.dependOn(&run_bench_cli.step);',
    'bench_step.dependOn(&run_bench_cli.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-cli:",
    "\t@$(ZIG) build bench-cli",
    "check-release-cli-benchmark-suite:",
    "\t@$(ZIG) build bench-cli -- -i 1 -q",
    "\t@python3 scripts/checks/release/check_release_cli_benchmark_suite_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Representative CLI Benchmark Suite",
    "For Stage 9, the representative CLI benchmark suite on the canonical benchmark lane is `zig build bench-cli`.",
    "Treat this suite as the owned front-end CLI evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-cli` through `benchmarks/bench_cli.cpp`, and the suite measures `cli/lex_large_fixture`, `cli/parse_large_fixture`, `cli/parse_hello_world`, and `cli/parse_basic_module_import` against shipped examples and fixtures that mirror `vj lex` plus checkout `vj run` / `vj build` source-loading work.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or perf-lab router scripts for this representative CLI suite; those may remain maintainer aids, but they do not close the Stage 9 CLI-suite checkbox unless the same change updates this section, the canonical `bench-cli` step, and the focused checker together.",
    "Use `make bench-cli` only as a thin convenience wrapper around `zig build bench-cli`; the build step itself remains the owner, and maintainer-facing CLI benchmark wording must point at that owned lane instead of a secondary script wrapper.",
    "Run `make check-release-cli-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_cli.cpp`, the suite fixtures/examples, or maintainer-facing CLI benchmark wording so the representative CLI suite stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-cli-benchmark-suite` after editing CLI benchmark docs, `build.zig` benchmark ownership, `benchmarks/bench_cli.cpp`, or the suite fixtures/examples.",
    "- Treat `docs/project/RELEASE.md#representative-cli-benchmark-suite` as the canonical owner for the Stage 9 representative CLI benchmark suite: use `zig build bench-cli` on the canonical benchmark lane, keep the owned workloads on `cli/lex_large_fixture`, `cli/parse_large_fixture`, `cli/parse_hello_world`, and `cli/parse_basic_module_import`, and do not silently swap that suite to shell wrappers, perf-lab scripts, or unrelated benchmark helpers.",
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
            failures.append(f"missing benchmark module CLI anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile CLI benchmark line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release CLI benchmark line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing CLI benchmark line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
