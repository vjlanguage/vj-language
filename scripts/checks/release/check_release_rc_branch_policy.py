#!/usr/bin/env python3
"""
Lock the Stage 9 RC candidate branch procedure to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical RC Candidate Branch Procedure",
    "Use this block as the single release-governance owner for how a Stage 9 RC candidate branch is created and named.",
    "When the current public line is preparing an RC candidate, create exactly one candidate branch from the current validated Beta candidate branch before any RC tag, candidate bundle archive, or approver review record is prepared.",
    "For the current workflow, that source branch is the validated Beta branch `release/<previous-beta-release-identity>`, so the RC candidate branch must be created from the current tip of that Beta candidate branch only after the RC release identity and the prerequisite Beta -> RC promotion evidence owners are already aligned.",
    "The RC candidate branch name must be exactly `release/<release-identity>`, and for an RC candidate `<release-identity>` must already be an RC prerelease string of the form `v<major>.<minor>.<patch>-rc.<N>`.",
    "Do not create an RC candidate branch from `develop`, from `main`, from a detached candidate commit, or under an alternate prefix such as `beta/`, `candidate/`, `rc/`, or `release-rc/`; the RC lane must inherit the already-validated Beta candidate branch tip and continue using the same `release/<release-identity>` branch namespace so later tag/archive/approval owners reuse one canonical identity string.",
    "Treat `Canonical Release Identity Consistency`, `Canonical Release-Stage Promotion Evidence Bundle`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this branch-creation lane; this section fixes the RC candidate branch source and naming rule, not the full RC validation bundle.",
    "Run `make check-release-rc-branch-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing RC candidate branch wording so the Stage 9 RC branch procedure stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-rc-branch-policy` after editing Stage 9 release-governance docs, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing RC candidate branch wording.",
    "- Treat `docs/project/RELEASE.md#canonical-rc-candidate-branch-procedure` as the canonical owner for the Stage 9 RC candidate branch lane: create the branch from the current validated Beta candidate branch `release/<previous-beta-release-identity>`, name it exactly `release/<release-identity>`, and require `<release-identity>` to already be a `v<major>.<minor>.<patch>-rc.<N>` prerelease string before any RC tag, candidate bundle archive, or approver review record is prepared.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] define how RC candidate branches are created and named",
    "    - `docs/project/RELEASE.md` now adds `Canonical RC Candidate Branch Procedure`, explicitly fixing the current workflow to cut RC candidates from the current validated Beta candidate branch `release/<previous-beta-release-identity>` and to name them exactly `release/<release-identity>` where `<release-identity>` is already a `v<major>.<minor>.<patch>-rc.<N>` prerelease string. `docs/CONTRIBUTING.md`, `Makefile`, and focused checker `scripts/checks/release/check_release_rc_branch_policy.py` now keep that RC branch procedure executable instead of leaving it implicit in the generic release-branch example.",
    "    - Focused verification `make check-release-rc-branch-policy` passed on the current commit, which closes this child checkbox; the next active child in document order is `define how GA candidate branches/tags are created and named`.",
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
        "check-release-rc-branch-policy:",
        "\t@python3 scripts/checks/release/check_release_rc_branch_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile rc-branch-policy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release rc-branch-policy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing rc-branch-policy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 rc-branch-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
