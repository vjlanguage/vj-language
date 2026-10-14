#!/usr/bin/env python3
"""
Lock the Stage 9 changelog-prep checklist gate to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Prep Changelog Readiness",
    "Use this block as the single release-governance owner for changelog readiness on the Stage 9 release-prep checklist.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, the repository-root `CHANGELOG.md` must already be ready for the current `<release-identity>`: keep the exact current release heading, keep the active `Unreleased` lane coherent, and make the current release notes body ready to reuse in the release draft without ad-hoc rewrite.",
    "The release-prep checklist must treat changelog readiness as an explicit gate, not as an implied follow-up after binaries are already built or tags are already pushed.",
    "The focused proof for this checklist child is `make check-release-changelog-notes-maturity` plus `make check-release-changelog-unreleased`; both must stay green before this changelog-prep lane counts as ready.",
    "Treat `Release Procedure -> Step 3: Update Changelog` and the GitHub release draft step below as downstream consumers of this owner, not as alternate definitions of when changelog prep is complete.",
    "Run `make check-release-prep-changelog-readiness` after editing this section, `CHANGELOG.md`, `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording so changelog readiness stays an explicit Stage 9 gate.",
    "- [ ] CHANGELOG.md is ready for the current `<release-identity>` before candidate build/tagging; `make check-release-changelog-notes-maturity` and `make check-release-changelog-unreleased` are green",
    "make check-release-changelog-notes-maturity",
    "make check-release-changelog-unreleased",
    "make check-release-prep-changelog-readiness",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-prep-changelog-readiness` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording about candidate changelog readiness.",
    "- Treat `docs/project/RELEASE.md#canonical-release-prep-changelog-readiness` as the canonical owner for the current Stage 9 changelog-prep gate: before candidate build/tagging starts, `CHANGELOG.md` must already be ready for the current `<release-identity>` and both changelog-focused checks must stay green.",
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
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-prep-changelog-readiness:",
        "\t@python3 scripts/checks/release/check_release_prep_changelog_readiness.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile changelog-readiness line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release changelog-readiness line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing changelog-readiness line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
