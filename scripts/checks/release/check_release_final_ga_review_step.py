#!/usr/bin/env python3
"""
Lock the final Stage 9 GA evidence review step to one explicit pre-tag owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-final-ga-review-step:",
    "\t@$(MAKE) check-release-ga-branch-tag-policy",
    "\t@$(MAKE) check-release-candidate-evidence-bundle",
    "\t@$(MAKE) check-release-tag-approval",
    "\t@python3 scripts/checks/release/check_release_final_ga_review_step.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final GA Evidence Review Step",
    "Use this block as the single release-governance owner for the last mandatory review step that must happen before a public Stage 9 GA tag is created.",
    "Before `Release Procedure -> Step 6: Create Tag` may create the final stable `<release-identity>` tag, one current project maintainer must perform an explicit final GA evidence review on the current validated RC candidate branch tip instead of treating the GA tag itself as the start of validation.",
    "- GA branch/tag source confirmation: `make check-release-ga-branch-tag-policy` is green, so the final stable tag still comes from the current validated RC candidate branch tip rather than from a new GA-only branch, detached commit, or older prerelease lane",
    "- candidate archive confirmation: `make check-release-candidate-evidence-bundle` is green, so the current candidate evidence archive still names one stable archive path and one same-candidate identity for the evidence being reviewed",
    "- approver review-bundle confirmation: `make check-release-tag-approval` is green, so the current maintainer authority plus the exact approval-facing review bundle stay explicit on that same candidate lane",
    "Record this final GA evidence review step in the candidate evidence archive or approver notes before tagging continues; do not leave the review handoff only in chat, shell history, or private memory.",
    "Treat `Canonical GA Candidate Branch And Tag Procedure`, `Canonical Candidate Evidence Bundle Archive`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this step. This section owns the final pre-tag review handoff itself, not the deeper content rules of those prerequisite lanes.",
    "Run `make check-release-final-ga-review-step` after editing this section, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about the last review step before a public GA tag.",
    "This same owner also closes the exact Stage 9 GA launch-gate child `current final GA evidence review handoff stays explicit on the same candidate lane`: the GA branch/tag source lane, candidate evidence archive, and approval review bundle must all stay green together on the same validated RC candidate branch tip before the launch gate may treat the final review handoff as explicit here.",
    "Before a public GA tag is created, complete the explicit final GA evidence review step instead of treating `git tag` as the start of validation:",
    "make check-release-final-ga-review-step",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-final-ga-review-step` after editing Stage 9 release-governance docs, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about the final review step before a public GA tag.",
    "- Treat `docs/project/RELEASE.md#canonical-final-ga-evidence-review-step` as the canonical owner for the last public-GA pre-tag handoff and the Stage 9 GA launch-gate child `current final GA evidence review handoff stays explicit on the same candidate lane`: before the stable `<release-identity>` tag is created, the current maintainer must keep the GA branch/tag lane, candidate evidence archive, and approval review bundle green together on the same validated RC candidate branch tip instead of using `git tag` as the start of validation.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] GA tag is the final output of validation, not the start of it",
    "  - [x] current GA candidate source branch stays on the validated RC branch and the final public tag stays on the stable `<release-identity>` lane",
    "  - [x] current final GA evidence review handoff stays explicit on the same candidate lane",
    "    - `docs/project/RELEASE.md` now also treats `Canonical Final GA Evidence Review Step` as the canonical owner for this exact GA child, `docs/CONTRIBUTING.md` routes contributor-facing final-review-handoff edits through that same owner, and `scripts/checks/release/check_release_final_ga_review_step.py` now requires this checked GA line too so `make check-release-final-ga-review-step` closes the launch-gate final-review-handoff lane itself instead of leaving it implied by the product queue.",
    "    - Focused verification `make check-release-final-ga-review-step` passed on the current commit, which closes this child and leaves the next active child in document order as `current final public tag action remains blocked on attached same-candidate evidence references`.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Only tag public GA once evidence is attached and reviewed",
    "  - [x] define the review step that must happen before a public GA tag is allowed",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining blocker was governance-only rather than another compiler/runtime defect: the release owner already defined the validated RC candidate branch lane, the candidate evidence archive, and the approval review bundle, but the Stage 9 product queue still had no exact closure note proving that one explicit maintainer review handoff must happen before the final public GA tag is allowed.",
    "    - `docs/project/RELEASE.md` already owns `Canonical Final GA Evidence Review Step`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` exposes `make check-release-final-ga-review-step`, and `scripts/checks/release/check_release_final_ga_review_step.py` now also keeps this exact Stage 9 product child aligned with the same pre-tag review lane instead of leaving the product queue behind the GA gate truth.",
    "    - Focused verification `make check-release-final-ga-review-step` passed on the current commit, which closes this child and leaves the next active child in document order as `require evidence attachment before the final public tag action`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile final-ga-review line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release final-ga-review line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing final-ga-review line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate final-ga-review line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo final-ga-review line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
