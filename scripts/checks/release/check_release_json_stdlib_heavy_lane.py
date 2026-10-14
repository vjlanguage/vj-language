#!/usr/bin/env python3
"""
Keep the current Stage 9 JSON stdlib-heavy lane tied to one named benchmark owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'run_bench_json_stdlib_heavy.addFileArg(b.path("tests/bugs/testJsonNativeValuesRegression.vj"));',
    'run_bench_json_stdlib_heavy.addFileArg(b.path("tests/bugs/testJsonSiblingExports.vj"));',
    'run_bench_json_stdlib_heavy.addFileArg(b.path("tests/express/testStringJsonBinarySafetyRegression.vj"));',
    'const bench_json_stdlib_heavy_step = b.step(',
    '"bench-json-stdlib-heavy",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-json-stdlib-heavy:",
    "\t@$(ZIG) build bench-json-stdlib-heavy",
    "check-release-json-stdlib-heavy-lane:",
    "\t@$(ZIG) build bench-json-stdlib-heavy -- -i 1 -q",
    "\t@python3 scripts/checks/release/check_release_json_stdlib_heavy_lane.py",
)

REQUIRED_BENCH_LINES: tuple[str, ...] = (
    "json/run_native_values_regression",
    "json/run_sibling_exports_regression",
    "json/run_binary_safety_regression",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical JSON Stdlib-Heavy Lane",
    "Use this block as the single release-governance owner for the Stage 9 product child `JSON stdlib-heavy repeat-run lane is named and current`.",
    "The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `benchmarks/bench_json.cpp` and ruled out because the maintained JSON-heavy workloads already existed on the current source/build path: `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` already ran through the canonical C++ benchmark executable and surfaced as `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression` on `zig build bench-json`.",
    "The canonical closure proof for this child is `make check-release-json-stdlib-heavy-lane`.",
    "That focused proof must confirm `zig build bench-json-stdlib-heavy` stays bound to `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` on the named workloads `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression`, without widening this turn into a stress/repeat-run execution lane or swapping the owner to shell wrappers.",
    "Run `make check-release-json-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_json.cpp`, the Stage 9 JSON stdlib-heavy child, or this section so the named JSON stdlib-heavy lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-json-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_json.cpp`, the Stage 9 JSON stdlib-heavy child, or contributor-facing wording about the current named JSON-heavy lane.",
    "- Treat `docs/project/RELEASE.md#canonical-json-stdlib-heavy-lane` as the canonical owner for the Stage 9 product child `JSON stdlib-heavy repeat-run lane is named and current`: keep `zig build bench-json-stdlib-heavy` bound to `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` on the named workloads `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression` instead of reconstructing the lane from `bench-json`, loop notes, or ad-hoc shell reruns.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] JSON stdlib-heavy repeat-run lane is named and current",
    "Verification: `make check-release-json-stdlib-heavy-lane`",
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
    bench_text = (repo_root / "benchmarks/bench_json.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig JSON stdlib-heavy line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile JSON stdlib-heavy line: {line}")

    for line in REQUIRED_BENCH_LINES:
        print(f"required_bench={line}")
        if line not in bench_text:
            failures.append(f"missing bench_json JSON stdlib-heavy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release JSON stdlib-heavy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing JSON stdlib-heavy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 JSON stdlib-heavy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
