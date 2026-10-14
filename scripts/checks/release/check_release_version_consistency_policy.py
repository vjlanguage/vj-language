#!/usr/bin/env python3
"""
Lock the mandatory Stage 9 version-consistency check set to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Version Consistency Checks",
    "Use this block as the single release-governance owner for which version-consistency checks must be automated before a candidate build, branch, tag, or release draft is treated as ready.",
    "Use this section as the single owner for the Stage 9 product parent `Add automation or scripts to validate version consistency before tagging`.",
    "Use this section as the single owner for the Stage 9 product child `version strings and release docs stay in sync`.",
    "- `make check-release-public-doc-maturity`: proves README, FAQ, stage docs, Express docs, and changelog keep the same current release identity and maturity line as the canonical Stage 9 owner docs.",
    "- `make check-release-cli-version-identity`: proves the built `vj --version` first line still matches `VJ_CLI_VERSION_LINE` from `include/vj/version.hpp`.",
    "- `make check-release-aux-tool-version-identity`: proves the built auxiliary-tool binaries (`vjc`, `vjbuild`, `vjfmt`, `vjpm`, `vjdoc`) all print the same current `VJ_RELEASE_TAG` from `include/vj/version.hpp` on their first `--version` line.",
    "- `make check-release-identity`: proves the current release tag, changelog heading, `VERSION`, `VERSION-NOTES.md`, and published `vj-<version>-<target>` artifact naming all stay on the same release identity.",
    "- `make check-release-version-sources`: proves `include/vj/version.hpp` remains the canonical compiled source while `VERSION`, `CHANGELOG.md`, and `VERSION-NOTES.md` remain audited mirrors instead of competing owners.",
    "- `make check-release-version-sync`: proves the current release identity still propagates from `include/vj/version.hpp` through the built CLI, audited mirrors, and branch/tag/archive naming rules.",
    "Run `make check-release-version-consistency` as the canonical pre-tag docs/version/changelog consistency lane for the current Stage 9 release identity.",
    "The canonical closure proof for that child is `make check-release-version-consistency`.",
    "Public release-governance docs should either quote this exact automated check set directly or link back to this section as the canonical owner for Stage 9 version-consistency automation.",
    "Run `make check-release-version-consistency-policy` after editing this section or contributor-facing wording about which version-consistency checks are mandatory before tagging so the required automated check set stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-version-consistency` before treating a candidate build, branch, tag, or release draft as ready; that command is the canonical Stage 9 docs/version/changelog consistency lane for the current release identity.",
    "- Treat `docs/project/RELEASE.md#canonical-version-consistency-checks` as the canonical owner for which automated version-consistency checks are mandatory before tagging: public-doc maturity/version identity, CLI version identity, auxiliary-tool version identity, release identity consistency, version-source ownership, and full version-sync propagation must all stay green together.",
    "- Treat `docs/project/RELEASE.md#canonical-version-consistency-checks` as the canonical owner for the Stage 9 product parent `Add automation or scripts to validate version consistency before tagging`: keep `make check-release-version-consistency` green before that parent is considered closed.",
    "- Treat `docs/project/RELEASE.md#canonical-version-consistency-checks` as the canonical owner for the Stage 9 product child `version strings and release docs stay in sync`: keep `make check-release-version-consistency` green before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Add automation or scripts to validate version consistency before tagging",
    "  - [x] version strings and release docs stay in sync",
    "    - `docs/project/RELEASE.md` now makes `Canonical Version Consistency Checks` the explicit owner for this exact product child, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, and `scripts/checks/release/check_release_version_consistency_policy.py` now requires this Stage 9 child to stay checked against the same maintained proof lane. Focused verification `make check-release-version-consistency-policy && make check-release-version-consistency` passed on the current commit, which closes this child and leaves the next active child in document order as `maintainers know what evidence is required before tagging`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-version-consistency-policy:",
        "\t@python3 scripts/checks/release/check_release_version_consistency_policy.py",
        "check-release-version-consistency:",
        "\t@$(MAKE) check-release-public-doc-maturity",
        "\t@$(MAKE) check-release-cli-version-identity",
        "\t@$(MAKE) check-release-aux-tool-version-identity",
        "\t@$(MAKE) check-release-identity",
        "\t@$(MAKE) check-release-version-sources",
        "\t@$(MAKE) check-release-version-sync",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile version-consistency line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical version-consistency line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing version-consistency line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product version-consistency line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
