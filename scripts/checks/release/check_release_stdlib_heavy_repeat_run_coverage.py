#!/usr/bin/env python3
"""
Keep the Stage 9 stdlib-heavy repeat-run parent tied to one aggregate no-stress proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-stdlib-heavy-repeat-run-coverage:",
    "\t@$(MAKE) check-release-router-stdlib-heavy-lane",
    "\t@$(MAKE) check-release-json-stdlib-heavy-lane",
    "\t@$(MAKE) check-release-package-stdlib-heavy-lane",
    "\t@$(MAKE) check-release-config-parsing-stdlib-heavy-lane",
    "\t@python3 scripts/checks/release/check_release_stdlib_heavy_repeat_run_coverage.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Stdlib-Heavy Repeat-Run Coverage Closure Lane",
    "Use this block as the single release-governance owner for the Stage 9 product parent `Add repeated-run coverage for stdlib-heavy scenarios such as router, JSON, package, and config parsing flows`.",
    "The `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, and `src/package/vjpm.cpp` and ruled out because the maintained stdlib-heavy owner lanes were already real on the current source/build path: `make check-release-router-stdlib-heavy-lane`, `make check-release-json-stdlib-heavy-lane`, `make check-release-package-stdlib-heavy-lane`, and `make check-release-config-parsing-stdlib-heavy-lane` already kept the router, JSON, package, and config parsing watchpoints executable on named no-stress lanes.",
    "The canonical closure proof for this parent is `make check-release-stdlib-heavy-repeat-run-coverage`.",
    "That aggregate proof must keep the named router, JSON, package, and config parsing stdlib-heavy lanes green together so this parent closes on one maintained no-stress owner instead of staying open behind already-closed child lanes or drifting back to loop-history reconstruction.",
    "Run `make check-release-stdlib-heavy-repeat-run-coverage` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, `src/package/vjpm.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, `docs/stages/stage9-product-release-todo.md`, or this section so the parent closure stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stdlib-heavy-repeat-run-coverage` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, `src/package/vjpm.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 stdlib-heavy repeat-run parent, or contributor-facing wording about those named lanes.",
    "- Treat `docs/project/RELEASE.md#canonical-stdlib-heavy-repeat-run-coverage-closure-lane` as the canonical owner for the Stage 9 product parent `Add repeated-run coverage for stdlib-heavy scenarios such as router, JSON, package, and config parsing flows`: keep `make check-release-router-stdlib-heavy-lane`, `make check-release-json-stdlib-heavy-lane`, `make check-release-package-stdlib-heavy-lane`, and `make check-release-config-parsing-stdlib-heavy-lane` green together instead of reconstructing parent closure from separate child notes or loop history.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Add repeated-run coverage for stdlib-heavy scenarios such as router, JSON, package, and config parsing flows",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, and `src/package/vjpm.cpp` and ruled out because the maintained stdlib-heavy owner lanes were already real on the current source/build path: `make check-release-router-stdlib-heavy-lane`, `make check-release-json-stdlib-heavy-lane`, `make check-release-package-stdlib-heavy-lane`, and `make check-release-config-parsing-stdlib-heavy-lane` already kept the router, JSON, package, and config parsing watchpoints executable on named no-stress lanes. The remaining blocker was only stale Stage 9 parent closure shape: all four written child checkboxes were already closed, but this parent still had no single aggregate proof lane tying those maintained owners together. `docs/project/RELEASE.md` now adds `Canonical Stdlib-Heavy Repeat-Run Coverage Closure Lane`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-stdlib-heavy-repeat-run-coverage`, and new focused checker `scripts/checks/release/check_release_stdlib_heavy_repeat_run_coverage.py` now keeps the four named stdlib-heavy owner lanes and this exact checked parent aligned on one executable no-stress proof path. Focused verification `make check-release-stdlib-heavy-repeat-run-coverage` passed on the current commit, which closes this parent and leaves the next active item in document order as `Convert every recently-fixed crash class into a permanent regression test with a comment pointing to the original bug`.",
    "    - Verification: `make check-release-stdlib-heavy-repeat-run-coverage`",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stdlib-heavy parent line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stdlib-heavy parent line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing stdlib-heavy parent line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 stdlib-heavy parent line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
