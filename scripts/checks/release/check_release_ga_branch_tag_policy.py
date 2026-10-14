#!/usr/bin/env python3
"""
Lock the Stage 9 GA candidate branch/tag procedure to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Candidate Branch And Tag Procedure",
    "Use this block as the single release-governance owner for how a Stage 9 GA candidate inherits its final branch and tag identity.",
    "When the current public line is preparing a GA candidate, do not cut a new GA-only branch; keep exactly one candidate lane by promoting the current validated RC candidate branch into the final GA candidate source before any public GA tag or GitHub release is created.",
    "For the current workflow, that source branch is the validated RC branch `release/<previous-rc-release-identity>`, so the GA candidate must be approved from the current tip of that RC candidate branch only after the RC -> GA promotion evidence owners and approver-facing review bundle are already aligned.",
    "The final GA tag name must be exactly `<release-identity>`, and for a GA candidate `<release-identity>` must already be a stable release string of the form `v<major>.<minor>.<patch>` with no `-alpha.*`, `-beta.*`, or `-rc.*` suffix.",
    "Do not create a `ga/<release-identity>` branch, do not rename the validated RC branch to a second GA branch, and do not create the final GA tag from `develop`, from an older Beta branch, from a detached candidate commit, or under an alternate tag prefix such as `ga/`, `release-ga/`, or `candidate/`; the GA lane reuses the validated RC branch tip and promotes only the final stable tag identity.",
    "Treat `Canonical Release Identity Consistency`, `Canonical Release-Stage Promotion Evidence Bundle`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this GA promotion lane; this section fixes the final GA candidate branch/tag source and naming rule, not the full public-release validation bundle.",
    "Run `make check-release-ga-branch-tag-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing GA candidate branch/tag wording so the Stage 9 GA promotion procedure stays explicit.",
    "- GA candidate: do not create a new branch; keep the current validated RC candidate branch as the final candidate source lane as defined by `Canonical GA Candidate Branch And Tag Procedure`.",
    "- GA promotion must create the final stable `<release-identity>` tag from the current validated RC candidate branch tip instead of from a new GA-only branch or detached commit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-branch-tag-policy` after editing Stage 9 release-governance docs, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing GA candidate branch/tag wording.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-candidate-branch-and-tag-procedure` as the canonical owner for the Stage 9 GA candidate branch/tag lane: keep the current validated RC candidate branch `release/<previous-rc-release-identity>` as the only GA candidate source lane, create no new GA-only branch, and require the final public tag to be exactly the stable `v<major>.<minor>.<patch>` release identity before any public GA release is created.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] GA tag is the final output of validation, not the start of it",
    "  - [x] current GA candidate source branch stays on the validated RC branch and the final public tag stays on the stable `<release-identity>` lane",
    "    - `docs/stages/stage9-ga-launch-gate.md` now splits the parent `GA tag is the final output of validation, not the start of it` into exact child checkboxes, and `scripts/checks/release/check_release_ga_branch_tag_policy.py` now also requires this exact checked GA child so `make check-release-ga-branch-tag-policy` closes the launch-gate branch/tag-source lane itself instead of leaving it implied by the broader product queue and release-governance owners.",
    "    - Focused verification `make check-release-ga-branch-tag-policy` passed on the current commit, which closes this child and leaves the next active child in document order as `current final GA evidence review handoff stays explicit on the same candidate lane`.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] define how GA candidate branches/tags are created and named",
    "    - `docs/project/RELEASE.md` now adds `Canonical GA Candidate Branch And Tag Procedure`, explicitly fixing the current workflow to keep the validated RC candidate branch `release/<previous-rc-release-identity>` as the only GA candidate source lane, forbid creating a second GA-only branch, and require the final public tag to be exactly the stable `v<major>.<minor>.<patch>` release identity with no prerelease suffix. `docs/CONTRIBUTING.md`, `Makefile`, and focused checker `scripts/checks/release/check_release_ga_branch_tag_policy.py` now keep that GA branch/tag procedure executable instead of leaving GA promotion implicit in the generic branch/tag examples.",
    "    - Focused verification `make check-release-ga-branch-tag-policy` passed on the current commit, which closes this child checkbox plus the parent `Create a candidate release branch procedure for Beta, RC, and GA`; the next active child in document order is `rerun declared test/build gates on the candidate commit`.",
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
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-ga-branch-tag-policy:",
        "\t@python3 scripts/checks/release/check_release_ga_branch_tag_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile ga-branch-tag-policy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release ga-branch-tag-policy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing ga-branch-tag-policy line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate ga-branch-tag-policy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 ga-branch-tag-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
