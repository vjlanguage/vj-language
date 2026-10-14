#!/usr/bin/env python3
"""
Close the Stage 9 aggregate upgrade-path acceptance lane on one focused proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-path:",
    "\t@$(MAKE) check-release-upgrade-replacement",
    "\t@$(MAKE) check-release-prerelease-leftovers",
    "\t@$(MAKE) check-release-upgrade-baseline",
    "\t@$(MAKE) check-release-upgrade-observation",
    "\t@$(MAKE) check-release-upgrade-pair-readiness",
    "\t@$(MAKE) check-release-upgrade-proof",
    "\t@$(MAKE) check-release-rollback-policy",
    "\t@$(MAKE) check-release-rollback-state",
    "\t@python3 scripts/checks/release/check_release_upgrade_path_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Upgrade Path Closure Lane",
    "At Stage 9, treat `upgrade path is documented and tested` as closed only when one focused proof lane keeps replacement safety, incompatible-leftover handling, prerelease baseline selection, observed migration notes, upgrade-pair readiness, focused older-to-newer proof, and rollback/downgrade scope green together.",
    "The aggregate upgrade-path lane is `make check-release-upgrade-path`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat upgrade documentation and testing as closed:",
    "- `make check-release-upgrade-replacement`",
    "- `make check-release-prerelease-leftovers`",
    "- `make check-release-upgrade-baseline`",
    "- `make check-release-upgrade-observation`",
    "- `make check-release-upgrade-pair-readiness`",
    "- `make check-release-upgrade-proof`",
    "- `make check-release-rollback-policy`",
    "- `make check-release-rollback-state`",
    "Treat this section together with `Upgrade Replacement Safety Policy`, `Incompatible Prerelease Leftover Detection And Cleanup`, `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Prior Prerelease Upgrade-Pair Readiness`, `Focused Prior Prerelease Upgrade Proof`, and `Rollback And Downgrade Support Decision` as the canonical owner for the Stage 9 upgrade-path acceptance lane.",
    "Run `make check-release-upgrade-path` after editing upgrade/rollback docs, prerelease-upgrade wording, leftover or migration-note claims, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about tested older-to-newer prerelease upgrades so the Stage 9 upgrade path stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-path` after editing upgrade/rollback docs, prerelease-upgrade wording, leftover or migration-note claims, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about tested older-to-newer prerelease upgrades.",
    "- Treat `docs/project/RELEASE.md#upgrade-path-closure-lane` as the canonical owner for the Stage 9 upgrade-path acceptance lane: keep replacement safety, incompatible-leftover handling, prerelease baseline selection, observed migration notes, upgrade-pair readiness, focused older-to-newer proof, and rollback/downgrade scope green together before treating upgrade documentation and testing as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] upgrade path is documented and tested",
    "  - [x] the Stage 9 acceptance lane names the aggregate upgrade-path owner for replacement safety, leftover handling, prerelease baseline, observed migration notes, upgrade-pair readiness, focused proof, and rollback scope",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-path line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release upgrade-path line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing upgrade-path line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 upgrade-path line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
