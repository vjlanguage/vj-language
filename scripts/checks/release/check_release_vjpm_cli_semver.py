#!/usr/bin/env python3
"""Lock the Stage 9 vjpm CLI SemVer rule to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_VJPM_LINES = (
    'printf("\\nStage 9 CLI flag/exit-code/behavior SemVer contract:\\n");',
    'printf("  Compatibility is measured at the shipped vjpm command boundary: documented command names,\\n");',
    'printf("  documented aliases and global flags, success-vs-error exit code class, and the documented\\n");',
    'printf("  observable behavior/output contract for each shipped Beta or experimental command.\\n");',
    'printf("  MAJOR: remove/rename a documented command, alias, or flag; invert success/failure exit code\\n");',
    'printf("  class; or break a documented command behavior/output contract without same-change demotion.\\n");',
    'printf("  MINOR: add a backward-compatible command, alias, or flag, or extend command output/behavior\\n");',
    'printf("  in a documented way that preserves existing success/error meaning.\\n");',
    'printf("  PATCH: compatible fixes or wording clarifications that preserve documented flags, exit-code\\n");',
    'printf("  class, and observable command behavior.\\n");',
)

REQUIRED_TEST_LINES = (
    "TEST(vjpm_cli_semver_contract_preserves_help_version_and_exit_code_behavior)",
    'ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "help", stdout_path, sizeof(stdout_path)) == 0);',
    'ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "--version", stdout_path, sizeof(stdout_path)) == 0);',
    'ASSERT(run_vjpm_cli_status_in_dir(temp_dir, "unknown-command", stdout_path, sizeof(stdout_path)) != 0);',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 VJPM CLI SemVer Contract",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-cli-semver-contract` as the canonical owner for",
    "At Stage 9, `vjpm` CLI compatibility is measured at the shipped command boundary:",
    "- documented command names",
    "- documented aliases and global flags",
    "- success-vs-error exit code class",
    "- documented observable behavior/output contracts for shipped `Beta` or `experimental` commands",
    "- `MAJOR`: remove or rename a documented command, alias, or flag; invert success/failure exit",
    "- `MINOR`: add a backward-compatible command, alias, or flag, or extend documented output or",
    "- `PATCH`: compatible fixes or wording clarifications that preserve documented flags, exit-code",
    "Stdlib package API compatibility and manifest/lockfile schema evolution remain separate semver children",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM CLI SemVer Contract",
    "`define semver rules for `vjpm` CLI flags, exit codes, and behavior changes`.",
    "At Stage 9, `vjpm` CLI compatibility is measured at the shipped command boundary:",
    "- documented command names",
    "- documented aliases and global flags",
    "- success-vs-error exit code class",
    "- documented observable behavior/output contracts for shipped `Beta` or `experimental` commands",
    "- `MAJOR`: remove or rename a documented command, alias, or flag; invert success/failure exit",
    "- `MINOR`: add a backward-compatible command, alias, or flag, or extend documented output or",
    "- `PATCH`: compatible fixes or wording clarifications that preserve documented flags, exit-code",
    "This child does not own stdlib package API compatibility or manifest/lockfile schema evolution.",
    "Run `make check-release-vjpm-cli-semver` after editing `src/package/vjpm.cpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-cli-semver-contract` as the canonical owner for the Stage 9 package-manager child `define semver rules for `vjpm` CLI flags, exit codes, and behavior changes`: keep the shipped `vjpm` help surface, `tests/package/test_vjpm.cpp`, the package-manager docs, and `make check-release-vjpm-cli-semver` aligned on the same command/alias/flag/exit-code behavior boundary instead of silently widening this rule into stdlib package API or manifest/lockfile semver.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] define semver rules for `vjpm` CLI flags, exit codes, and behavior changes",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-cli-semver` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-cli-semver:",
    "\t@python3 scripts/checks/release/check_release_vjpm_cli_semver.py",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(VJPM_CPP.read_text(), REQUIRED_VJPM_LINES, failures, "vjpm help line")
    require_lines(TEST_VJPM.read_text(), REQUIRED_TEST_LINES, failures, "vjpm CLI proof line")
    require_lines(PACKAGE_DOC.read_text(), REQUIRED_PACKAGE_DOC_LINES, failures, "package doc line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_DOC_LINES, failures, "release doc line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing doc line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKEFILE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 vjpm CLI SemVer contract is aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
