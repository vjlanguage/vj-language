#!/usr/bin/env python3
"""
Lock the representative module-heavy benchmark suite to one canonical benchmark lane.

This Stage 9 check keeps the module-heavy benchmark suite tied to:
- the canonical `build.zig` `bench-module` step
- the loader-owned parse/semantic/IR benchmark core behind `benchmarks/bench_module.cpp`
- the default `zig build bench` benchmark graph rather than shell wrappers
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_module_exe = b.addExecutable(.{',
    '.name = "bench_module",',
    '"benchmarks/bench_module.cpp",',
    'run_bench_module.addFileArg(b.path("tests/module/workstream2/testModuleTwoHopImport.vj"));',
    'run_bench_module.addFileArg(b.path("tests/module/workstream2/testModuleThreeHopImport.vj"));',
    'run_bench_module.addFileArg(b.path("tests/module/workstream2/testModuleDiamondImport.vj"));',
    'run_bench_module.addFileArg(b.path("tests/module/workstream2/testModuleEntryPhaseImport.vj"));',
    'run_bench_module.addFileArg(b.path("tests/module/workstream2/testModuleCallbackRefImport.vj"));',
    'const bench_module_step = b.step("bench-module",',
    'bench_module_step.dependOn(&run_bench_module.step);',
    'bench_step.dependOn(&run_bench_module.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-module:",
    "\t@$(ZIG) build bench-module",
    "check-release-module-benchmark-suite:",
    "\t@$(ZIG) build bench-module -- -i 1 -q",
    "\t@python3 scripts/checks/release/check_release_module_benchmark_suite_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Representative Module-Heavy Benchmark Suite",
    "For Stage 9, the representative module-heavy benchmark suite on the canonical benchmark lane is `zig build bench-module`.",
    "Treat this suite as the owned module-heavy evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-module` through `benchmarks/bench_module.cpp`, and the suite measures `modules/compile_two_hop_import`, `modules/compile_three_hop_import`, `modules/compile_diamond_import`, `modules/compile_entry_phase_import`, and `modules/compile_callback_ref_import` against the checked-in `tests/module/workstream2` import graphs that mirror current loader-owned parse/semantic/IR module ordering in the VJ Language C++ source layer.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or perf-lab router scripts for this representative module-heavy suite; those may remain maintainer aids, but they do not close the Stage 9 module-heavy benchmark checkbox unless the same change updates this section, the canonical `bench-module` step, and the focused checker together.",
    "Use `make bench-module` only as a thin convenience wrapper around `zig build bench-module`; the build step itself remains the owner, and maintainer-facing module benchmark wording must point at that owned lane instead of a secondary script wrapper.",
    "Run `make check-release-module-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_module.cpp`, or the module-heavy workload fixtures so the representative module-heavy suite stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-module-benchmark-suite` after editing module benchmark docs, `build.zig` benchmark ownership, `benchmarks/bench_module.cpp`, or the module-heavy workload fixtures.",
    "- Treat `docs/project/RELEASE.md#representative-module-heavy-benchmark-suite` as the canonical owner for the Stage 9 representative module-heavy benchmark suite: use `zig build bench-module` on the canonical benchmark lane, keep the owned workloads on `modules/compile_two_hop_import`, `modules/compile_three_hop_import`, `modules/compile_diamond_import`, `modules/compile_entry_phase_import`, and `modules/compile_callback_ref_import`, and do not silently swap that suite to shell wrappers, perf-lab scripts, or unrelated benchmark helpers.",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing benchmark module anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile module benchmark line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release module benchmark line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing module benchmark line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
