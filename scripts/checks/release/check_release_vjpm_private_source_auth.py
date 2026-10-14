#!/usr/bin/env python3
"""Lock the Stage 9 vjpm private/auth source rule to one owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_H = ROOT / "include/vj/package.hpp"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
TEST_VJPM = ROOT / "tests/package/test_vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_PACKAGE_H_LINES = (
    "const char* auth_token;         // Future auth token hook; Stage 9 vjpm CLI does not wire auth yet",
    " * This includes private/authenticated registry expectations: auth_token exists here only as a",
    " * low-level future hook, not as a shipped credential/login contract for the current CLI.",
)

REQUIRED_VJPM_LINES = (
    'printf("  private/authenticated registry login, token, or credential recovery workflows\\n");',
    'printf("  No shipped auth input is wired into vjpm yet: login/token/credential workflows stay\\n");',
    'printf("  future work until the real CLI dispatches and verifies private registry auth.\\n");',
)

REQUIRED_TEST_LINES = (
    "TEST(vjpm_help_and_package_docs_define_private_source_auth_expectations)",
    'ASSERT(strstr(help_text, "private/authenticated registry login, token, or credential recovery workflows") != nullptr);',
    'ASSERT(strstr(doc_text, "## Stage 9 Private Source/Auth Expectations") != nullptr);',
    'ASSERT(strstr(doc_text, "The low-level `VJRegistryConfig.auth_token` field in `include/vj/package.hpp` remains a future") != nullptr);',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 Private Source/Auth Expectations",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-private-sourceauth-expectations` as the canonical owner",
    "At Stage 9, private/authenticated package-source expectations are intentionally fail-closed:",
    "- The shipped `vjpm` CLI does not implement `login`, token bootstrap, credential prompts, or",
    "  private-registry session recovery as a supported workflow.",
    "- The low-level `VJRegistryConfig.auth_token` field in `include/vj/package.hpp` remains a future",
    "  implementation hook only; it is not proof of a shipped Stage 9 auth contract.",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM Private Source/Auth Expectations",
    "`document private source/auth expectations`.",
    "At Stage 9, private/authenticated package-source expectations are:",
    "- the shipped `vjpm` CLI does not implement `login`, token bootstrap, credential prompts, or",
    "  private-registry session recovery as a supported workflow",
    "- low-level fields such as `VJRegistryConfig.auth_token` remain future implementation hooks only",
    "Run `make check-release-vjpm-private-source-auth` after editing `include/vj/package.hpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-vjpm-private-source-auth` after editing `include/vj/package.hpp`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about Stage 9 private/auth package-source expectations.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-private-sourceauth-expectations` as the canonical owner for the Stage 9 package-manager child `document private source/auth expectations`: keep the shipped `vjpm` help surface, the low-level registry/auth owner comments, the package-manager docs, and `make check-release-vjpm-private-source-auth` aligned on the rule that private/authenticated registry flows remain future work until the real CLI ships and verifies them.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] document private source/auth expectations",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-private-source-auth` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-private-source-auth:",
    "\t@python3 scripts/checks/release/check_release_vjpm_private_source_auth.py",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(PACKAGE_H.read_text(), REQUIRED_PACKAGE_H_LINES, failures, "package header line")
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

    print("Stage 9 vjpm private/auth source expectations are aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
