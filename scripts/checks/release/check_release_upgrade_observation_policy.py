#!/usr/bin/env python3
"""
Lock the first observed prerelease-upgrade behavior and migration-note contract.

This focused checker keeps the first Stage 9 prerelease-upgrade proof lane
explicit by requiring one exact observed upgrade behavior and migration-note
contract for the baseline move from v0.2.0-beta.1 to the current release
bundle root.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Observed Prior Prerelease Upgrade Behavior And Migration Notes",
    "For the first supported prerelease-upgrade proof lane, the observed move from `vj-v0.2.0-beta.1-<target>/` to the newer `<release-identity>/` bundle root is selection of a new unpacked bundle root, not in-place mutation of the older prerelease bundle.",
    "After the newer archive is unpacked, the supported executable becomes `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` only when the user intentionally switches to that new bundle path.",
    "The older `vj-v0.2.0-beta.1-<target>/` bundle root remains untouched and still runnable until the user manually deletes that older bundle root as prerelease-leftover cleanup.",
    "No supported step in this first public upgrade proof mutates PATH, rewrites files inside the older bundle root, or reuses the repo-dev helper lane as part of the public unpack-and-run upgrade contract.",
    "Required migration note for this lane: update any launch script, shell alias, service unit, deployment manifest, or manual command that still points at `vj-v0.2.0-beta.1-<target>/bin/vj[.exe]` so it points at the newer `<release-identity>/bin/vj[.exe]` path before calling the upgrade complete.",
    "Required leftover note for this lane: once the newer bundle path is verified, delete `vj-v0.2.0-beta.1-<target>/` manually if that older prerelease bundle is no longer needed.",
    "Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Upgrade Replacement Safety Policy`, and `Incompatible Prerelease Leftover Detection And Cleanup` as the canonical owner for the first observed prerelease-upgrade behavior and migration-note contract.",
    "Run `make check-release-upgrade-observation` after editing this section, prerelease-upgrade wording, leftover/migration-note claims, or contributor-facing upgrade observations so the first observed upgrade lane stays exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-observation` after editing prerelease-upgrade wording, leftover/migration-note claims, or contributor-facing upgrade observations.",
    "- Treat `docs/project/RELEASE.md#observed-prior-prerelease-upgrade-behavior-and-migration-notes` as the canonical owner for the first Stage 9 observed prerelease-upgrade lane: moving from `v0.2.0-beta.1` to the newer release means selecting the new unpacked bundle path, not mutating the old bundle in place.",
    "- Treat the required migration note for that lane as explicit: update any launch script, shell alias, service unit, deployment manifest, or manual command that still points at `vj-v0.2.0-beta.1-<target>/bin/vj[.exe]` so it points at the newer `<release-identity>/bin/vj[.exe]` path before claiming the upgrade is complete.",
    "- Treat the required leftover note for that lane as explicit: once the newer bundle path is verified, delete `vj-v0.2.0-beta.1-<target>/` manually if that older prerelease bundle is no longer needed.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-upgrade-observation"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-observation:",
    "\t@python3 scripts/checks/release/check_release_upgrade_observation_policy.py",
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
            failures.append(f"missing upgrade-observation release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing upgrade-observation contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh upgrade-observation line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-observation line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
