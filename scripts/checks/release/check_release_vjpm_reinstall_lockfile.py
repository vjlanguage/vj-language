#!/usr/bin/env python3
"""Lock the Stage 9 plain reinstall vjpm lockfile-reuse proof to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] validate re-install reuses that lockfile state correctly",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM Re-Install Lockfile Reuse",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`validate re-install reuses that lockfile state correctly`.",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)`",
    "- plain `vjpm install` reuses `vj.lock` as the reinstall baseline when it already exists",
    "- the reinstall keeps the locked direct and transitive package graph instead of drifting",
    "- the rewritten lockfile still records the same locked graph after a successful reinstall",
    "- project-relative `source = \"vj_packages/<name>\"` paths remain stable across the reinstall",
    "Run `make check-release-vjpm-reinstall-lockfile` after editing",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "### Re-Install Lockfile Reuse",
    "The current Stage 9 plain reinstall proof for this contract is",
    "`TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)` in",
    "- plain `vjpm install` reuses the existing `vj.lock` graph as its reinstall baseline",
    "- the reinstall keeps the locked direct and transitive package versions instead of drifting",
    "- the rewritten `vj.lock` still records that same graph after the successful reinstall",
    "- each `source` entry stays on the installed project-relative `vj_packages/<name>` path after the reinstall",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-reinstall-lockfile` after editing `src/package/package.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the plain reinstall `vj.lock` contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-re-install-lockfile-reuse` as the canonical owner for the Stage 9 package-manager child `validate re-install reuses that lockfile state correctly`: keep the plain reinstall lockfile-reuse contract aligned with the real `vjpm` CLI proof in `tests/package/test_vjpm.cpp` and the lock-aware install semantics owned by `src/package/package.cpp`.",
]

REQUIRED_TEST_LINES = [
    "TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)",
    "ASSERT_STR_EQ(lock_before, lock_after);",
    'create_registry_package(registry_dir, "leaf-pkg", "2.0.0");',
    'create_registry_package_with_dependency(registry_dir, "demo-pkg", "1.2.3", "leaf-pkg",',
    'ASSERT_EQ(leaf_entry->version.patch, 1);',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-reinstall-lockfile:",
    "\t@python3 scripts/checks/release/check_release_vjpm_reinstall_lockfile.py",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    package_doc_text = PACKAGE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    test_text = TEST_VJPM.read_text()
    makefile_text = MAKEFILE.read_text()

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release owner line")
    require_lines(package_doc_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(test_text, REQUIRED_TEST_LINES, failures, "CLI proof line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm plain reinstall lockfile reuse stays aligned across the Stage 9 owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
