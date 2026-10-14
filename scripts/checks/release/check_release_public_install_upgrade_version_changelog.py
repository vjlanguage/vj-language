#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 install/upgrade/version/changelog workflow proof.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-install-upgrade-version-changelog:",
    "\t@$(MAKE) check-release-public-install-surface",
    "\t@$(MAKE) check-release-install-modes",
    "\t@$(MAKE) check-release-candidate-clean-machine-onboarding",
    "\t@$(MAKE) check-release-prior-prerelease-upgrade",
    "\t@$(MAKE) check-release-version-source-truth",
    "\t@$(MAKE) check-release-version-consistency",
    "\t@$(MAKE) check-release-changelog-structure-credible",
    "\t@python3 scripts/checks/release/check_release_public_install_upgrade_version_changelog.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public Install/Upgrade/Version/Changelog Workflow Proof",
    "Use this section as the single release-governance owner for the Stage 9 exit criterion `public install, upgrade, versioning, and changelog workflows are proven`.",
    "The canonical closure proof for that exit criterion is `make check-release-public-install-upgrade-version-changelog`.",
    "That aggregate lane must rerun `make check-release-public-install-surface`, `make check-release-install-modes`, `make check-release-candidate-clean-machine-onboarding`, `make check-release-prior-prerelease-upgrade`, `make check-release-version-source-truth`, `make check-release-version-consistency`, and `make check-release-changelog-structure-credible` together so the current public install surface, supported install modes, clean-machine onboarding lane, prerelease-upgrade lane, current version-source truth, version-consistency lane, and changelog-credibility lane stay green on one maintained Stage 9 release workflow instead of being treated as unrelated governance notes.",
    "Treat `Canonical Public Install Surface`, `Canonical Install Modes Policy`, `Canonical Candidate Clean-Machine Onboarding`, `Canonical Prior-Prerelease Upgrade Proof`, `Canonical Version Source Truth Proof`, `Canonical Version Consistency Checks`, and `Canonical Changelog Credibility Proof` as the downstream focused owners for those seven prerequisite lanes. This aggregate lane closes only the exact Stage 9 exit criterion about proving public install, upgrade, versioning, and changelog workflows.",
    "Run `make check-release-public-install-upgrade-version-changelog` after editing release install/onboarding wording, upgrade policy wording, version-source/version-sync wording, changelog workflow wording, `docs/stages/stage9-product-release-todo.md`, or contributor-facing claims about Stage 9 public install/upgrade/version/changelog readiness.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-install-upgrade-version-changelog` after editing release install/onboarding wording, upgrade policy wording, version-source/version-sync wording, changelog workflow wording, `docs/stages/stage9-product-release-todo.md`, or contributor-facing claims about Stage 9 public install/upgrade/version/changelog readiness.",
    "- Treat `docs/project/RELEASE.md#canonical-public-installupgradeversionchangelog-workflow-proof` as the canonical owner for the Stage 9 exit criterion `public install, upgrade, versioning, and changelog workflows are proven`: keep the current public install surface, supported install modes, clean-machine onboarding lane, prerelease-upgrade lane, version-source truth lane, version-consistency lane, and changelog-credibility lane green together before treating that exit criterion as closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] public install, upgrade, versioning, and changelog workflows are proven",
    "  - Progress (2026-07-03): the earlier product child `zig build test-vj-run-historical-stress` prints named imported-module same-test runner groups and repeat counts in the live stress lane` remains an explicit no-stress stall, and the later registry child `validate publish against that registry on a clean temp project once a shipped public registry exists` remains externally blocked on the absence of a shipped public registry, so this turn moved to the next focused-closable Stage 9 exit criterion in document order.",
    "  - `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance install/upgrade/version/changelog lanes and ruled out because the real owner paths were already green on the current source/build path: the public install surface lane, supported install modes lane, clean-machine onboarding lane, prerelease-upgrade lane, version-source truth lane, version-consistency lane, and changelog-credibility lane already existed as separate no-stress proofs.",
    "  - The remaining blocker was only stale Stage 9 queue ownership: this exit criterion still had no single maintained proof lane tying those seven already-closed workflow owners together, so the queue left public install, upgrade, versioning, and changelog readiness implied across separate policy notes and aggregate parents.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Public Install/Upgrade/Version/Changelog Workflow Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-public-install-upgrade-version-changelog`, and new focused checker `scripts/checks/release/check_release_public_install_upgrade_version_changelog.py` now keeps `make check-release-public-install-surface`, `make check-release-install-modes`, `make check-release-candidate-clean-machine-onboarding`, `make check-release-prior-prerelease-upgrade`, `make check-release-version-source-truth`, `make check-release-version-consistency`, and `make check-release-changelog-structure-credible` green together so this exit criterion cannot drift behind the already-maintained release workflow lanes.",
    "  - Focused verification `make check-release-public-install-upgrade-version-changelog` passed on the current commit, which closes this exit criterion and leaves the next focused-closable unchecked Stage 9 item in document order as `documentation consistently describes the same maturity level`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile public-install-upgrade-version-changelog line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release public-install-upgrade-version-changelog line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(
                f"missing contributing public-install-upgrade-version-changelog line: {line}"
            )

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(
                f"missing Stage 9 product public-install-upgrade-version-changelog line: {line}"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
