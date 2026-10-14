#!/usr/bin/env python3
"""
Lock the Stage 9 rollback/downgrade support decision for public release lanes.

This focused checker keeps the current release contract explicit that
rollback/downgrade is not yet a supported public flow until an exact owner,
state-preservation contract, commands, and proof lane are added together.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Rollback And Downgrade Support Decision",
    "At Stage 9, rollback/downgrade from a newer unpacked public release bundle to an older prerelease or stable bundle is not yet a supported public contract.",
    "The current public install/upgrade contract supports selecting a newer `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` bundle path and manually cleaning up older bundle roots later; it does not yet support a documented reverse move as a verified rollback lane.",
    "Do not describe deleting the newer bundle, repointing PATH, reviving an older bundle path, or reusing repo-dev helper symlinks as a supported rollback/downgrade proof lane in Stage 9.",
    "If a user must return to an older bundle today, treat that as manual unsupported recovery outside the current public release contract, not as supported rollback evidence.",
    "Do not claim rollback/downgrade support until the same change adds the exact supported version pair, owning bundle/path transition, preserved versus discarded state rules, user-facing commands, and focused verification for that rollback lane.",
    "Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Upgrade Replacement Safety Policy`, and `Incompatible Prerelease Leftover Detection And Cleanup` as the canonical owner for the current Stage 9 rollback/downgrade decision.",
    "Run `make check-release-rollback-policy` after editing this section, upgrade/rollback wording, install-mode state-transition claims, or contributor-facing rollback guidance so Stage 9 rollback support does not drift ahead of evidence.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-rollback-policy` after editing release rollback/downgrade docs, install-mode state-transition claims, or contributor-facing rollback guidance.",
    "- Treat `docs/project/RELEASE.md#rollback-and-downgrade-support-decision` as the canonical owner for the current Stage 9 rollback/downgrade decision: rollback from a newer unpacked bundle to an older prerelease/stable bundle is unsupported until an exact owner, preserved-state contract, commands, and focused verification land in the same change.",
    "- Do not describe deleting the newer bundle, repointing PATH, reviving an older bundle path, or reusing repo-dev helper symlinks as supported public rollback proof before that exact rollback lane is implemented and verified.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-rollback-policy"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-rollback-policy:",
    "\t@python3 scripts/checks/release/check_release_rollback_policy.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing rollback-policy release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing rollback-policy contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh rollback-policy line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile rollback-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
