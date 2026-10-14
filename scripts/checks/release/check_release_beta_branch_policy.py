#!/usr/bin/env python3
"""
Lock the Stage 9 Beta candidate branch procedure to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Beta Candidate Branch Procedure",
    "Use this block as the single release-governance owner for how a Stage 9 Beta candidate branch is created and named.",
    "When the current public line is preparing a Beta candidate, create exactly one candidate branch from the current integration branch used by `Release Procedure -> Step 1: Create Release Branch` before any Beta tag or release draft is prepared.",
    "For the current workflow, that integration branch is `develop`, so the Beta candidate branch must be created from the current `develop` tip after the candidate release identity and the prerequisite promotion evidence owners are already aligned.",
    "The Beta candidate branch name must be exactly `release/<release-identity>`, and for a Beta candidate `<release-identity>` must already be a Beta prerelease string of the form `v<major>.<minor>.<patch>-beta.<N>`.",
    "Do not create a Beta candidate branch from `main`, from a detached candidate commit, or under an alternate prefix such as `beta/`, `candidate/`, `rc/`, or `release-beta/`; the first candidate-branch lane stays `release/<release-identity>` so later tag/archive/checklist owners reuse the same identity string.",
    "Treat `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for this branch-creation lane; this section fixes the Beta candidate branch source and naming rule, not the full candidate validation bundle.",
    "Run `make check-release-beta-branch-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing Beta candidate branch wording so the Stage 9 Beta branch procedure stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-beta-branch-policy` after editing Stage 9 release-governance docs, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing Beta candidate branch wording.",
    "- Treat `docs/project/RELEASE.md#canonical-beta-candidate-branch-procedure` as the canonical owner for the Stage 9 Beta candidate branch lane: create the branch from the current `develop` integration tip, name it exactly `release/<release-identity>`, and require `<release-identity>` to already be a `v<major>.<minor>.<patch>-beta.<N>` prerelease string before any Beta tag or release draft is prepared.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] define how Beta candidate branches are created and named",
    "    - `docs/project/RELEASE.md` now adds `Canonical Beta Candidate Branch Procedure`, explicitly fixing the current workflow to cut Beta candidates from the `develop` integration tip and to name them exactly `release/<release-identity>` where `<release-identity>` is already a `v<major>.<minor>.<patch>-beta.<N>` prerelease string. `docs/CONTRIBUTING.md`, `Makefile`, and focused checker `scripts/checks/release/check_release_beta_branch_policy.py` now keep that Beta branch procedure executable instead of leaving it implicit in the generic release-branch example.",
    "    - Focused verification `make check-release-beta-branch-policy` passed on the current commit, which closes this child checkbox; the next active child in document order is `define how RC candidate branches are created and named`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-beta-branch-policy:",
        "\t@python3 scripts/checks/release/check_release_beta_branch_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile beta-branch-policy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release beta-branch-policy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing beta-branch-policy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 beta-branch-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
