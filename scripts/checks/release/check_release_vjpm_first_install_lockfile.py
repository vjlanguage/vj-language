#!/usr/bin/env python3
"""Lock the Stage 9 first-install vjpm lockfile-state proof to one owner lane."""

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
    "- [x] validate first install creates the expected lockfile state",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 VJPM First-Install Lockfile State",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`validate first install creates the expected lockfile state`.",
    "`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)`",
    "- a clean `vjpm install` writes `vj.lock` on the first successful install",
    "- the saved lockfile records the actual installed direct and transitive package graph",
    "- each saved `source` stays on the installed project-relative `vj_packages/<name>` path",
    "- leaf packages still persist `dependencies = []` so the first-install graph is explicit at every node",
    "Run `make check-release-vjpm-first-install-lockfile` after editing",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "### First-Install Lockfile State",
    "The current Stage 9 first-install proof for this contract is",
    "`TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)` in",
    "- the first successful `vjpm install` writes `vj.lock` immediately",
    "- the initial lockfile records the exact installed direct and transitive package graph",
    "- each `source` entry stays on the installed project-relative `vj_packages/<name>` path",
    "- leaf packages still persist `dependencies = []` so the graph stays explicit at every node",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-first-install-lockfile` after editing `src/package/package.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the first-install `vj.lock` contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-first-install-lockfile-state` as the canonical owner for the Stage 9 package-manager child `validate first install creates the expected lockfile state`: keep the first-install lockfile contract aligned with the real `vjpm` CLI proof in `tests/package/test_vjpm.cpp` and the installed-graph/path semantics owned by `src/package/package.cpp`.",
]

REQUIRED_TEST_LINES = [
    "TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)",
    "ASSERT_EQ(lockfile->entry_count, 2);",
    'ASSERT_STR_EQ(demo_entry->resolved_url, "vj_packages/demo-pkg");',
    'ASSERT_STR_EQ(leaf_entry->resolved_url, "vj_packages/leaf-pkg");',
    'ASSERT(strstr(lock_text, "dependencies = [\\"leaf-pkg\\"]") != nullptr);',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-first-install-lockfile:",
    "\t@python3 scripts/checks/release/check_release_vjpm_first_install_lockfile.py",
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

    print("vjpm first-install lockfile state stays aligned across the Stage 9 owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
