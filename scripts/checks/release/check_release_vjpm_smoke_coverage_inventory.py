#!/usr/bin/env python3
"""Lock the Stage 9 vjpm smoke-only help/version inventory to real proof owners."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] release command-coverage inventory matches the current install/list proof owners",
    "- [x] release support-tier inventory matches the shipped list/ls proof owners",
    "- [x] help/version smoke-coverage inventory stays aligned with the current completed Stage 9 queue state",
]

REQUIRED_RELEASE_LINES = [
    "## Documented VJPM Help/Version Surfaces With Smoke-Level Coverage",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`help/version smoke-coverage inventory stays aligned with the current completed Stage 9 queue state`.",
    "The adjacent Stage 9 package-manager inventory lanes for implemented command coverage and shipped",
    "support tiers are already closed on their own proof owners. This remaining inventory is only for",
    "| `help`, `--help`, `-h` | `TEST(vjpm_help_examples_match_manual_stage9_source_contract)` and `TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract)` in `tests/package/test_vjpm.cpp` | These lanes keep the help text and package-doc wording synchronized with the shipped CLI contract, but they do not exercise deeper package-manager lifecycle behavior beyond the help/manual-source truth surface. |",
    "| `--version`, `-v` | `make check-release-aux-tool-version-identity` | This lane proves only the built `vjpm` release identity line from `include/vj/version.hpp`; it does not exercise package-manager command behavior beyond version output. |",
    "Run `make check-release-vjpm-smoke-coverage-inventory` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "## Documented Help/Version Surfaces With Smoke-Level Coverage",
    "Use this inventory as the Stage 9 owner for the remaining documented `vjpm` help/version surfaces",
    "| `help`, `--help`, `-h` | `TEST(vjpm_help_examples_match_manual_stage9_source_contract)` and `TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract)` in `tests/package/test_vjpm.cpp` | These lanes keep the shipped help text and package docs synchronized, but they do not exercise deeper package-manager lifecycle behavior beyond the help/manual-source contract. |",
    "| `--version`, `-v` | `make check-release-aux-tool-version-identity` | This lane proves only the built `vjpm` release identity line; it does not exercise package-manager command behavior beyond version output. |",
    "The adjacent Stage 9 inventory lanes for implemented command coverage, shipped support tiers,",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-smoke-coverage-inventory` after editing `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about keeping the remaining documented `vjpm` help/version surfaces on the smoke-only lane.",
    "- Treat `docs/project/RELEASE.md#documented-vjpm-helpversion-surfaces-with-smoke-level-coverage` as the canonical owner for the Stage 9 package-manager child `help/version smoke-coverage inventory stays aligned with the current completed Stage 9 queue state`: keep those smoke-only surfaces aligned with the shipped CLI dispatch in `src/package/vjpm.cpp`, the help/doc-sync tests in `tests/package/test_vjpm.cpp`, `make check-release-aux-tool-version-identity`, and the already-closed adjacent command-coverage/support-tier inventories.",
]

REQUIRED_TEST_NAMES = [
    "TEST(vjpm_help_examples_match_manual_stage9_source_contract)",
    "TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract)",
]

REQUIRED_SOURCE_LINES = [
    'if (strcmp(command, "help") == 0 || strcmp(command, "--help") == 0 ||',
    'if (strcmp(command, "--version") == 0 || strcmp(command, "-v") == 0) {',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-smoke-coverage-inventory:",
    "\t@python3 scripts/checks/release/check_release_vjpm_smoke_coverage_inventory.py",
    "\t@$(MAKE) check-release-aux-tool-version-identity",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def forbid_lines(text: str, forbidden: list[str], failures: list[str], label: str) -> None:
    for line in forbidden:
        if line in text:
            failures.append(f"stale {label}: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    package_text = PACKAGE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    test_text = TEST_VJPM.read_text()
    source_text = VJPM_CPP.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release inventory line")
    require_lines(package_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc inventory line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing inventory line")
    require_lines(test_text, REQUIRED_TEST_NAMES, failures, "vjpm help/doc smoke test")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source dispatch line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile inventory lane")
    forbid_lines(
        release_text,
        ["`inventory documented `help` / `--version` surfaces that exist but only have smoke-level coverage`."],
        failures,
        "release wording",
    )
    forbid_lines(
        package_text,
        ["Future Stage 9 queue items still decide which documented aliases and option variants remain only"],
        failures,
        "package doc wording",
    )
    forbid_lines(
        contributing_text,
        ["inventory documented `help` / `--version` surfaces that exist but only have smoke-level coverage"],
        failures,
        "contributing wording",
    )

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm smoke-only help/version inventory matches the documented Stage 9 proof owners.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
