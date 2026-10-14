#!/usr/bin/env python3
"""
Lock the representative JSON-heavy stdlib benchmark suite to one canonical lane.

This Stage 9 check keeps the JSON-heavy benchmark suite tied to:
- the canonical `build.zig` `bench-json` step
- the compile-and-run benchmark owner behind `benchmarks/bench_json.cpp`
- the default `zig build bench` benchmark graph rather than shell wrappers
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_json_exe = b.addExecutable(.{',
    '.name = "bench_json",',
    '"benchmarks/bench_json.cpp",',
    'run_bench_json.addFileArg(b.path("tests/bugs/testJsonNativeValuesRegression.vj"));',
    'run_bench_json.addFileArg(b.path("tests/bugs/testJsonSiblingExports.vj"));',
    'run_bench_json.addFileArg(b.path("tests/express/testStringJsonBinarySafetyRegression.vj"));',
    'const bench_json_step = b.step("bench-json",',
    'bench_json_step.dependOn(&run_bench_json.step);',
    'bench_step.dependOn(&run_bench_json.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-json:",
    "\t@$(ZIG) build bench-json",
    "check-release-json-benchmark-suite:",
    "\t@$(ZIG) build bench-json -- -i 1 -q",
    "\t@python3 scripts/checks/release/check_release_json_benchmark_suite_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Representative JSON-Heavy Stdlib Benchmark Suite",
    "For Stage 9, the representative JSON-heavy stdlib benchmark suite on the canonical benchmark lane is `zig build bench-json`.",
    "Treat this suite as the owned JSON-heavy stdlib evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-json` through `benchmarks/bench_json.cpp`, and the suite measures `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression` against the checked-in `std/json`-heavy regressions `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` that mirror current parse/stringify/object-array/native-value behavior in the VJ Language C++ source layer.",
    "Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or Express/web perf-lab scripts for this representative JSON-heavy stdlib suite; those may remain maintainer aids, but they do not close the Stage 9 JSON-heavy benchmark checkbox unless the same change updates this section, the canonical `bench-json` step, and the focused checker together.",
    "Use `make bench-json` only as a thin convenience wrapper around `zig build bench-json`; the build step itself remains the owner, and maintainer-facing JSON benchmark wording must point at that owned lane instead of a secondary script wrapper.",
    "Run `make check-release-json-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_json.cpp`, or the JSON-heavy workload fixtures so the representative JSON-heavy stdlib suite stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-json-benchmark-suite` after editing JSON-heavy benchmark docs, `build.zig` benchmark ownership, `benchmarks/bench_json.cpp`, or the JSON-heavy workload fixtures.",
    "- Treat `docs/project/RELEASE.md#representative-json-heavy-stdlib-benchmark-suite` as the canonical owner for the Stage 9 representative JSON-heavy stdlib benchmark suite: use `zig build bench-json` on the canonical benchmark lane, keep the owned workloads on `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression`, and do not silently swap that suite to shell wrappers, perf-lab scripts, or unrelated benchmark helpers.",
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

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig JSON benchmark anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile JSON benchmark line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release JSON benchmark line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing JSON benchmark line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
