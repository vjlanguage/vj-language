#!/usr/bin/env python3
"""Lock the Stage 9 vjpm remote-source rule to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_CPP = ROOT / "src/package/package.cpp"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_PACKAGE_CPP_LINES = (
    " * 3. No other shipped Stage 9 source lane; non-file remote/private registries",
    " *    are rejected by the real vjpm CLI before package-manager setup.",
)

REQUIRED_VJPM_LINES = (
    'printf("                  Only file:// local registry paths are accepted today; authenticated\\n");',
    'printf("                  remote/private registries are not a shipped Stage 9 CLI contract.\\n");',
    'printf("  Non-file VJPM_REGISTRY values fail closed instead of pretending a remote/auth registry\\n");',
    'printf("  workflow exists.\\n");',
)

REQUIRED_TEST_LINES = (
    "TEST(vjpm_help_and_package_docs_define_remote_source_behavior)",
    'ASSERT(strstr(help_text, "Focused Stage 9 file-backed validation registry source (for example file:///tmp/vj-registry)") != nullptr);',
    'ASSERT(strstr(doc_text, "## Stage 9 Remote Source Behavior") != nullptr);',
    'ASSERT(strstr(doc_text, "Non-`file://` registry URLs, including `https://...` and other network registry") != nullptr);',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 Remote Source Behavior",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-remote-source-behavior` as the canonical owner for",
    "At Stage 9, the only shipped remote package source behavior is the focused",
    "`VJPM_REGISTRY=file://...` environment hook for a local file-backed registry.",
    "- Non-`file://` registry URLs, including `https://...` and other network registry endpoints, are",
    "  rejected by the shipped CLI instead of attempting a remote fetch.",
    "- This child defines remote-source behavior only; private/authenticated registry expectations stay",
    "  on the separate Stage 9 child for source/auth behavior.",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM Remote Source Behavior",
    "`document remote source behavior`.",
    "At Stage 9, the shipped remote-source rule is:",
    "- the only shipped remote package source behavior is the focused `VJPM_REGISTRY=file://...`",
    "  environment hook for a local file-backed registry",
    "- non-`file://` registry URLs, including `https://...` and other network registry endpoints, are",
    "  rejected by the shipped CLI instead of attempting a remote fetch",
    "Run `make check-release-vjpm-remote-source` after editing `src/package/package.cpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-vjpm-remote-source` after editing `src/package/package.cpp`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the shipped remote package-source contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-remote-source-behavior` as the canonical owner for the Stage 9 package-manager child `document remote source behavior`: keep the shipped `vjpm` help surface, the package-manager docs, the low-level package owner comments, and `make check-release-vjpm-remote-source` aligned on the rule that only `VJPM_REGISTRY=file://...` is shipped while non-file network registry URLs remain unsupported.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] document remote source behavior",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-remote-source` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-remote-source:",
    "\t@python3 scripts/checks/release/check_release_vjpm_remote_source.py",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(PACKAGE_CPP.read_text(), REQUIRED_PACKAGE_CPP_LINES, failures, "package owner line")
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

    print("Stage 9 vjpm remote-source behavior is aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
