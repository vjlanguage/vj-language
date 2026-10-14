#!/usr/bin/env python3
"""
Lock the Stage 9 migration-notes-prep checklist gate to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Prep Migration Notes Readiness",
    "Use this block as the single release-governance owner for migration-notes readiness on the Stage 9 release-prep checklist.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, the repository-root `VERSION-NOTES.md` must already be ready for the current `<release-identity>`: keep the exact current release heading, keep the supported-target and explicit-exclusion summary current, and make the migration/upgrade notes body ready to hand to an upgrader without ad-hoc rewrite.",
    "The release-prep checklist must treat migration-notes readiness as an explicit gate, not as a post-tag follow-up or a detail hidden inside a later support reply.",
    "The focused proof for this checklist child is `make check-release-changelog-notes-maturity` plus `make check-release-upgrade-observation`; both must stay green before this migration-notes-prep lane counts as ready.",
    "Treat `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Rollback And Downgrade Support Decision`, and the GitHub release draft step below as downstream consumers of this owner, not as alternate definitions of when migration-notes prep is complete.",
    "Run `make check-release-prep-migration-notes-readiness` after editing this section, `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording so migration-notes readiness stays an explicit Stage 9 gate.",
    "- [ ] VERSION-NOTES.md is ready for the current `<release-identity>` before candidate build/tagging; `make check-release-changelog-notes-maturity` and `make check-release-upgrade-observation` are green",
    "make check-release-changelog-notes-maturity",
    "make check-release-upgrade-observation",
    "make check-release-prep-migration-notes-readiness",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-prep-migration-notes-readiness` after editing `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording about candidate migration-notes readiness.",
    "- Treat `docs/project/RELEASE.md#canonical-release-prep-migration-notes-readiness` as the canonical owner for the current Stage 9 migration-notes-prep gate: before candidate build/tagging starts, `VERSION-NOTES.md` must already be ready for the current `<release-identity>` and both migration-notes-focused checks must stay green.",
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
        "check-release-prep-migration-notes-readiness:",
        "\t@$(MAKE) check-release-changelog-notes-maturity",
        "\t@$(MAKE) check-release-upgrade-observation",
        "\t@python3 scripts/checks/release/check_release_prep_migration_notes_readiness.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile migration-notes-readiness line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release migration-notes-readiness line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing migration-notes-readiness line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
