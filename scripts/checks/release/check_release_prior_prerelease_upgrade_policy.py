#!/usr/bin/env python3
"""
Close the Stage 9 prior-prerelease upgrade parent on one focused proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-prior-prerelease-upgrade:",
    "\t@$(MAKE) check-release-upgrade-baseline",
    "\t@$(MAKE) check-release-upgrade-observation",
    "\t@$(MAKE) check-release-upgrade-pair-readiness",
    "\t@$(MAKE) check-release-upgrade-proof",
    "\t@python3 scripts/checks/release/check_release_prior_prerelease_upgrade_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Prior Prerelease Upgrade Closure Lane",
    "At Stage 9, treat `Validate upgrade from prior prerelease versions` as closed only when one focused proof lane keeps the baseline selection, observed migration notes, checked-in newer release identity, and the first older-to-newer upgrade proof green together.",
    "The aggregate prior-prerelease upgrade lane is `make check-release-prior-prerelease-upgrade`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat prior-prerelease upgrade validation as closed:",
    "- `make check-release-upgrade-baseline`",
    "- `make check-release-upgrade-observation`",
    "- `make check-release-upgrade-pair-readiness`",
    "- `make check-release-upgrade-proof`",
    "Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Prior Prerelease Upgrade-Pair Readiness`, and `Focused Prior Prerelease Upgrade Proof` as the canonical owner for the Stage 9 product parent `Validate upgrade from prior prerelease versions`.",
    "Run `make check-release-prior-prerelease-upgrade` after editing prerelease-upgrade docs, upgrade proof wording, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about validated older-to-newer prerelease upgrades so this Stage 9 parent stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-prior-prerelease-upgrade` after editing prerelease-upgrade docs, upgrade proof wording, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about validated older-to-newer prerelease upgrades.",
    "- Treat `docs/project/RELEASE.md#prior-prerelease-upgrade-closure-lane` as the canonical owner for the Stage 9 product parent `Validate upgrade from prior prerelease versions`: keep the baseline selection, observed migration notes, checked-in newer release identity, and focused older-to-newer proof green together before treating prior-prerelease upgrade validation as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Validate upgrade from prior prerelease versions",
    "  - [x] choose at least one prior prerelease version as the upgrade proof baseline",
    "  - [x] record the observed upgrade behavior and any required migration notes",
    "  - [x] advance the checked-in release identity beyond `v0.2.0-beta.1` before claiming executable prior-prerelease upgrade proof",
    "  - [x] record one focused unpacked-bundle upgrade proof from `vj-v0.2.0-beta.1-<target>/` to the newer `<release-identity>/` bundle root",
    "Verification: `make check-release-prior-prerelease-upgrade`",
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
            failures.append(f"missing Makefile prior-prerelease-upgrade line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release prior-prerelease-upgrade line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing prior-prerelease-upgrade line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 prior-prerelease-upgrade line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=prior prerelease upgrade parent stays closed on one focused baseline-to-proof lane")
    return 0


if __name__ == "__main__":
    sys.exit(main())
