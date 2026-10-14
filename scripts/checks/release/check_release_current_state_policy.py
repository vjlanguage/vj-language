#!/usr/bin/env python3
"""
Lock the canonical current public release state for Stage 9.

This focused checker keeps the public maturity claim tied to one owner section
in docs/project/RELEASE.md instead of leaving FAQ-era replacements implicit or
drifting back to stale 1.0.0 / production-ready wording.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Current Public Release State",
    "The truthful current public release state is: VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.",
    'Public docs must not describe the current line as `1.0.0`, "production-ready", or as a finished GA/stable release while the Stage 9 launch-blocking work remains open.',
    "FAQ, README, stage overviews, Express docs, release notes, and other contributor-facing maturity surfaces must either quote this release-state wording directly or route readers back to this section as the canonical owner.",
    "Run `make check-release-current-state` after editing this section, `docs/guides/FAQ.md`, or other contributor-facing maturity wording so the public release-state claim stays tied to one canonical owner.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.",
    "Treat [docs/project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording.",
)

FORBIDDEN_FAQ_LINES: tuple[str, ...] = (
    "*VJ Language Version: 1.0.0*",
    "VJ is production-ready",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-current-state:",
        "\t@python3 scripts/checks/release/check_release_current_state_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile current-state line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing current public release state line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ current-state line: {line}")

    for line in FORBIDDEN_FAQ_LINES:
        print(f"forbidden_faq={line}")
        if line in faq_text:
            failures.append(f"forbidden stale FAQ line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
