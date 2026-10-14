#!/usr/bin/env python3
"""
Lock FAQ maturity/version wording to the current Stage 9 release truth.

This focused Stage 9 check keeps docs/guides/FAQ.md aligned to the canonical
release owner docs instead of drifting back to stale 1.0.0 or production-ready
claims.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "For shipped GA `release-*` artifacts, the canonical public support list lives in the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).",
    "VJ is not yet public GA. Stage 9 productization and release work is still in progress, so treat the current line as Alpha / early Beta rather than a finished production release.",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
    "Large production deployments should wait for the Stage 9 GA release evidence and then evaluate the exact support tier and readiness claims against the release docs.",
)

FORBIDDEN_FAQ_LINES: tuple[str, ...] = (
    "*VJ Language Version: 1.0.0*",
    "VJ is production-ready",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Identity Consistency",
    "The current Stage 9 release identity is `v1.0.0-beta.1`.",
    "## Current Public Maturity Model",
    "README, FAQ, stage docs, and Express docs should either quote this maturity-model wording directly or route readers back to this section as the canonical owner for public maturity-model language.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release FAQ anchor: {line}")

    identity_match = re.search(
        r"The current Stage 9 release identity is `([^`]+)`\.",
        release_text,
    )
    if not identity_match:
        failures.append("could not extract current release identity from docs/project/RELEASE.md")
        current_identity = None
    else:
        current_identity = identity_match.group(1)
        print(f"release_identity={current_identity}")

    required_make_lines = (
        "check-release-faq-maturity:",
        "\t@python3 scripts/checks/release/check_release_faq_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile FAQ maturity line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ maturity line: {line}")

    if current_identity is not None:
        identity_line = (
            f"The current prerelease identity is `{current_identity}`. Treat "
            "[docs/project/RELEASE.md#release-identity-consistency]"
            "(../project/RELEASE.md#release-identity-consistency) as the canonical owner for "
            "release status, version identity, supported platforms, and prerelease/GA wording."
        )
        footer_line = f"*Current Release Identity: {current_identity} prerelease*"
        print(f"required_faq_identity={identity_line}")
        print(f"required_faq_footer={footer_line}")
        if identity_line not in faq_text:
            failures.append("FAQ current release identity drifted from docs/project/RELEASE.md")
        if footer_line not in faq_text:
            failures.append("FAQ footer release identity drifted from docs/project/RELEASE.md")

    for line in FORBIDDEN_FAQ_LINES:
        print(f"forbidden_faq={line}")
        if line in faq_text:
            failures.append(f"forbidden stale FAQ maturity line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
