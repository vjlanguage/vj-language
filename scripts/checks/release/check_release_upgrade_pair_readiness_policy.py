#!/usr/bin/env python3
"""
Lock the Stage 9 prior-prerelease upgrade-pair readiness boundary.

This focused checker keeps the current GA lane honest by requiring the Stage 9
docs to say plainly that the checked-in current release identity has already
advanced beyond the baseline prerelease, but that the first real older-to-newer
upgrade proof still remains an explicit open child until it is recorded.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Prior Prerelease Upgrade-Pair Readiness",
    "Executable prior-prerelease upgrade proof now has a real older-to-newer pair available because the checked-in current release identity has advanced beyond the baseline prerelease `v0.2.0-beta.1`.",
    "`VERSION` and `include/vj/version.hpp` now define `v1.0.0-beta.1`, so the first focused prior-prerelease upgrade lane now has a real older-to-newer pair available: `v0.2.0-beta.1` -> `v1.0.0-beta.1`.",
    "The remaining executable child for this lane is therefore not another migration-note rewrite or another version bump: it is recording one focused unpacked-bundle upgrade proof from the older prerelease bundle root `vj-v0.2.0-beta.1-<target>/` to the newer `<release-identity>/` bundle root.",
    "Run `make check-release-upgrade-pair-readiness` after editing this section, prerelease-upgrade closure wording, or contributor-facing claims about tested prior-prerelease upgrades so the first real older-to-newer proof boundary stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-pair-readiness` after editing prerelease-upgrade closure wording or contributor-facing claims about tested prior-prerelease upgrades.",
    "- Treat `docs/project/RELEASE.md#prior-prerelease-upgrade-pair-readiness` as the canonical owner for the first Stage 9 executable upgrade-pair boundary: the checked-in current release identity now advances beyond `v0.2.0-beta.1`, so the repo now has a real `v0.2.0-beta.1` -> current-release prerelease pair available for the first focused proof lane.",
    "- The remaining executable child on that lane is recording one focused unpacked-bundle upgrade proof from that older prerelease bundle root to the newer `<release-identity>/` bundle root.",
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-pair-readiness:",
    "\t@python3 scripts/checks/release/check_release_upgrade_pair_readiness_policy.py",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-upgrade-pair-readiness"',
)

REQUIRED_VERSION = "v1.0.0-beta.1"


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
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    version_text = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()

    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    print(f"current_version={version_text}")
    if version_text != REQUIRED_VERSION:
        failures.append(
            f"expected current checked-in release identity to remain {REQUIRED_VERSION} for this readiness boundary, got {version_text}"
        )

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing upgrade-pair release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing upgrade-pair contributing line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-pair line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh upgrade-pair line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
