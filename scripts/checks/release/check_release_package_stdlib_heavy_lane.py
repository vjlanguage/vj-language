#!/usr/bin/env python3
"""
Keep the current Stage 9 package stdlib-heavy lane tied to one named package owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const test_package_stdlib_heavy_step = b.step(',
    '"test-package-stdlib-heavy",',
    'test_package_stdlib_heavy_step.dependOn(&run_test_package.step);',
    'test_package_stdlib_heavy_step.dependOn(&run_test_vjpm.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "test-package-stdlib-heavy:",
    "\t@$(ZIG) build test-package-stdlib-heavy",
    "check-release-package-stdlib-heavy-lane:",
    "\t@$(ZIG) build test-package-stdlib-heavy",
    "\t@python3 scripts/checks/release/check_release_package_stdlib_heavy_lane.py",
)

REQUIRED_TEST_PACKAGE_LINES: tuple[str, ...] = (
    "TEST(pm_install_records_transitive_dependencies_in_lockfile) {",
    "TEST(pm_install_reuses_existing_lockfile_and_rejects_drifted_registry_sources) {",
)

REQUIRED_TEST_VJPM_LINES: tuple[str, ...] = (
    "TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project) {",
    "TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency) {",
    "TEST(vjpm_list_cli_reports_installed_package_manifests) {",
    "TEST(vjpm_run_cli_executes_named_script_from_project_root) {",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Package Stdlib-Heavy Lane",
    "Use this block as the single release-governance owner for the Stage 9 product child `package stdlib-heavy repeat-run lane is named and current`.",
    "The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `src/package/package.cpp` and ruled out because the maintained package-heavy workloads already existed on the current source/build path: `zig build test-package` already executed the lower-level lockfile/install package-runtime proofs in `tests/package/test_package.cpp` and the real `vjpm` CLI dependency flows in `tests/package/test_vjpm.cpp` on the same canonical C++ owner lane.",
    "The canonical closure proof for this child is `make check-release-package-stdlib-heavy-lane`.",
    "That focused proof must confirm `zig build test-package-stdlib-heavy` stays bound to `tests/package/test_package.cpp` plus `tests/package/test_vjpm.cpp`, with the maintained package-heavy proofs still covering lockfile/transitive install behavior and real `vjpm` install/add/update/list/run flows, without widening this turn into a stress/repeat-run execution lane or pretending the package watchpoint is only a docs note.",
    "Run `make check-release-package-stdlib-heavy-lane` after editing `build.zig`, `src/package/package.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 package stdlib-heavy child, or this section so the named package stdlib-heavy lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-package-stdlib-heavy-lane` after editing `build.zig`, `src/package/package.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 package stdlib-heavy child, or contributor-facing wording about the current named package-heavy lane.",
    "- Treat `docs/project/RELEASE.md#canonical-package-stdlib-heavy-lane` as the canonical owner for the Stage 9 product child `package stdlib-heavy repeat-run lane is named and current`: keep `zig build test-package-stdlib-heavy` bound to `tests/package/test_package.cpp` plus `tests/package/test_vjpm.cpp`, with lockfile/transitive install coverage and real `vjpm` install/add/update/list/run flows staying on the same maintained C++ owner lane instead of being reconstructed from broader package-manager acceptance notes or ad-hoc reruns.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] package stdlib-heavy repeat-run lane is named and current",
    "Verification: `make check-release-package-stdlib-heavy-lane`",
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
    test_package_text = (repo_root / "tests/package/test_package.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    test_vjpm_text = (repo_root / "tests/package/test_vjpm.cpp").read_text(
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
            failures.append(f"missing build.zig package stdlib-heavy line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile package stdlib-heavy line: {line}")

    for line in REQUIRED_TEST_PACKAGE_LINES:
        print(f"required_test_package={line}")
        if line not in test_package_text:
            failures.append(f"missing test_package package stdlib-heavy line: {line}")

    for line in REQUIRED_TEST_VJPM_LINES:
        print(f"required_test_vjpm={line}")
        if line not in test_vjpm_text:
            failures.append(f"missing test_vjpm package stdlib-heavy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release package stdlib-heavy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing package stdlib-heavy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 package stdlib-heavy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
