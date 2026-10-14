#!/usr/bin/env python3
"""Lock the Stage 9 vjpm local-path source rule to one owner lane."""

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
    'printf("  Local path sources are limited to project-local staged directories under\\n");',
    'printf("  vj_packages/<name>.\\n");',
    'printf("  Arbitrary relative paths, absolute filesystem paths, and manifest/CLI path\\n");',
    'printf("  dependency syntax are not a shipped Stage 9 contract.\\n");',
    'printf("  When install succeeds, vj.lock records the installed project-relative source\\n");',
    'printf("  path vj_packages/<name>, not the original host-local staging path.\\n");',
)

REQUIRED_TEST_LINES = (
    "TEST(vjpm_help_and_package_docs_define_local_path_source_behavior)",
    '"Local path sources are limited to project-local staged directories under",',
    '"## Stage 9 Local Path Source Behavior",',
    '"Arbitrary `../pkg`, `./vendor/pkg`, absolute filesystem paths, and manifest-level path",',
    '"dependency syntax are not a shipped `vjpm` contract yet.",',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 Local Path Source Behavior",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-local-path-source-behavior` as the canonical owner for",
    "At Stage 9, the only shipped local-path package source is the staged project directory",
    "`vj_packages/<name>/`.",
    "- Arbitrary `../pkg`, `./vendor/pkg`, absolute filesystem paths, and manifest-level path",
    "dependency syntax are not a shipped `vjpm` contract yet.",
    "When install succeeds, `vj.lock` records the installed project-relative source path",
    "`source = \"vj_packages/<name>\"` instead of preserving a host-local staging path.",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM Local Path Source Behavior",
    "`document local path source behavior`.",
    "At Stage 9, the shipped local-path source rule is:",
    "- the only shipped local-path package source is the staged project directory `vj_packages/<name>/`",
    "- `vjpm install`, `vjpm add`, and `vjpm update` do not accept arbitrary `../pkg`, `./vendor/pkg`,",
    "  absolute filesystem paths, or manifest-level path dependency syntax as a supported source lane",
    "- when install succeeds, `vj.lock` records the installed project-relative source path",
    "  `source = \"vj_packages/<name>\"` instead of preserving a host-local staging path",
    "Run `make check-release-vjpm-local-path-source` after editing `src/package/vjpm.cpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-vjpm-local-path-source` after editing `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the shipped local-path package-source contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-local-path-source-behavior` as the canonical owner for the Stage 9 package-manager child `document local path source behavior`: keep the shipped `vjpm` help surface, the package-manager docs, and `make check-release-vjpm-local-path-source` aligned on the rule that the only shipped local-path source is staged `vj_packages/<name>/`, while arbitrary filesystem path dependencies remain unsupported.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] document local path source behavior",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-local-path-source` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-local-path-source:",
    "\t@python3 scripts/checks/release/check_release_vjpm_local_path_source.py",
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

    print("Stage 9 vjpm local-path source behavior is aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
