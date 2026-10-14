#!/usr/bin/env python3
"""Lock the minimum Stage 9 candidate vjpm smoke path to one exact owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"

REQUIRED_STAGE9_LINES = [
    "- [x] choose the minimum package-manager smoke path required for every candidate release",
    "- [x] wire that smoke path into the release validation checklist",
    "  - [x] rerun package-manager smoke on the candidate",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 Minimum Candidate VJPM Smoke Path",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`choose the minimum package-manager smoke path required for every candidate release`.",
    "1. `zig build vjpm`",
    "2. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`",
    "3. `$VJ_ARTIFACT_ROOT/bin/vjpm --help`",
    "- `$VJ_ARTIFACT_ROOT/bin/vjpm --help` proves the shipped command/help surface still exposes the current",
    "The canonical checklist wiring for this smoke path is now explicit: rerun",
    "This same owner lane closes the candidate-release checklist child",
    "`rerun package-manager smoke on the candidate`; do not claim that child through broader",
    "Run `make check-release-vjpm-candidate-smoke` after editing this section,",
]

REQUIRED_PACKAGE_LINES = [
    "## Minimum Candidate Smoke Path",
    "The current minimum candidate `vjpm` smoke path is exactly:",
    "1. `zig build vjpm`",
    "2. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`",
    "3. `$VJ_ARTIFACT_ROOT/bin/vjpm --help`",
    "- this owner does not by itself claim `install`, `add`, `update`, `--frozen`, or clean-environment",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-candidate-smoke` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the exact minimum candidate `vjpm` smoke path.",
    "- Treat `docs/project/RELEASE.md#stage-9-minimum-candidate-vjpm-smoke-path` as the canonical owner for the Stage 9 package-manager child `choose the minimum package-manager smoke path required for every candidate release`: keep the candidate smoke lane fixed to `zig build vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjpm --version`, and `$VJ_ARTIFACT_ROOT/bin/vjpm --help`, keep it wired through the canonical pre-tag command sequence plus `Release Procedure -> Step 5: Test Release Build`, and do not silently widen this owner into lifecycle or release-matrix rerun claims.",
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-candidate-smoke:",
    "\t@python3 scripts/checks/release/check_release_vjpm_candidate_smoke.py",
]

REQUIRED_SOURCE_LINES = [
    'if (strcmp(command, "--version") == 0 || strcmp(command, "-v") == 0) {',
    'if (strcmp(command, "help") == 0 || strcmp(command, "--help") == 0 ||',
]

REQUIRED_TEST_LINES = [
    "TEST(vjpm_help_examples_match_manual_stage9_source_contract)",
    "TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract)",
    "TEST(vjpm_cli_semver_contract_preserves_help_version_and_exit_code_behavior)",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release owner line")
    require_lines(PACKAGE_DOC.read_text(), REQUIRED_PACKAGE_LINES, failures, "package-doc line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(VJPM_CPP.read_text(), REQUIRED_SOURCE_LINES, failures, "vjpm source dispatch line")
    require_lines(TEST_VJPM.read_text(), REQUIRED_TEST_LINES, failures, "vjpm proof line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 minimum candidate vjpm smoke path is fixed to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
