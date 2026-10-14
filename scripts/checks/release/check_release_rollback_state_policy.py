#!/usr/bin/env python3
"""
Lock the unsupported rollback-state boundary for Stage 9 public release lanes.

This focused checker keeps the current contract explicit about what state is
only passively preserved versus what is not restored by any supported rollback
lane while rollback/downgrade remains unsupported.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "For that unsupported manual recovery case, treat user-authored project files and any older unpacked bundle root that the user already kept as preserved only by virtue of not being touched yet; Stage 9 does not add a rollback tool, rollback script, or supported reverse transition that recreates them.",
    "Treat launch-path selections, PATH entries, shell aliases, service units, deployment manifests, helper-owned symlinks, and any other config that still points at the newer bundle as not preserved by a supported rollback lane: if a user edits those back manually, that is unsupported recovery work outside the current contract, not preserved rollback state.",
    "Treat package-manager state as not preserved or restored by rollback because package-manager distribution is out of scope for the current Stage 9 public install contract; no supported rollback lane may claim Homebrew/apt/winget/Chocolatey/Scoop/vjpm package downgrade or package-state recovery.",
    "Run `make check-release-rollback-state` after editing this section, preserved/discarded rollback-state wording, package-manager rollback claims, or contributor-facing rollback-state guidance so the unsupported rollback state boundary stays exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-rollback-state` after editing preserved/discarded rollback-state wording, package-manager rollback claims, or contributor-facing rollback-state guidance.",
    "- Treat unsupported rollback state boundaries as explicit: user-authored project files and any older unpacked bundle root the user already kept are only passively preserved, while launch-path config, PATH aliases/symlinks, service/deployment manifests, and package-manager state are not restored by any supported rollback lane in Stage 9.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-rollback-state"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-rollback-state:",
    "\t@python3 scripts/checks/release/check_release_rollback_state_policy.py",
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
            failures.append(f"missing rollback-state release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing rollback-state contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh rollback-state line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile rollback-state line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
