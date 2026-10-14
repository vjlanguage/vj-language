#!/usr/bin/env python3
"""
Lock the final public tag action to one explicit evidence-attachment owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-tag-evidence-attachment:",
    "\t@$(MAKE) check-release-final-ga-review-step",
    "\t@python3 scripts/checks/release/check_release_tag_evidence_attachment.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Final Public Tag Evidence Attachment",
    "Use this block as the single release-governance owner for the exact evidence references that must be attached before the final public Stage 9 tag action is allowed to proceed.",
    "Before a maintainer creates or pushes the final public `<release-identity>` tag, the tag action record for that same candidate identity must attach these exact evidence references instead of assuming the earlier review step is enough by itself:",
    "- the canonical candidate evidence archive path: `docs/completed/stage9-release-candidate-evidence.md`",
    "- the exact validation logs / approver review notes reference recorded for that same candidate identity inside the candidate evidence archive",
    "- the exact artifact/checksum and release-notes references recorded for that same candidate identity inside the candidate evidence archive",
    "The final public tag action must point at those exact attached evidence references on the same candidate lane before `git tag` or `git push origin <release-identity>` continues; do not leave the final public tag action detached from the archived evidence bundle, private shell history, or chat memory.",
    "Treat `Canonical Candidate Evidence Bundle Archive`, `Canonical Final GA Evidence Review Step`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this attachment lane. This section owns the final public tag action attachment requirement itself, not the deeper review or evidence-content policy.",
    "Run `make check-release-tag-evidence-attachment` after editing this section, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about which evidence references must be attached before the final public tag action.",
    "- [ ] The final public tag action for the current candidate `<release-identity>` attaches `docs/completed/stage9-release-candidate-evidence.md`, the exact validation logs / approver review notes reference, and the exact artifact/checksum plus release-notes references recorded for that same candidate identity before tagging continues",
    "make check-release-tag-evidence-attachment",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-tag-evidence-attachment` after editing Stage 9 release-governance docs, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about which evidence references must be attached before the final public tag action.",
    "- Treat `docs/project/RELEASE.md#canonical-final-public-tag-evidence-attachment` as the canonical owner for the last public tag-attachment lane: before a maintainer creates or pushes the final public `<release-identity>` tag, the tag action must attach the candidate evidence archive path plus the exact validation-log/approver-note and artifact/checksum/release-notes references recorded for that same candidate identity.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] GA tag is the final output of validation, not the start of it",
    "  - [x] current final public tag action remains blocked on attached same-candidate evidence references",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance owner lane and ruled out because the checked-in release identity plus canonical CLI release identity already remained aligned on `v1.0.0-beta.1`, while the maintained candidate evidence archive lane, final GA review handoff lane, and final public tag attachment owner were already green together on the same validated RC candidate lane.",
    "    - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the final public tag action back to `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, and `scripts/checks/release/check_release_tag_evidence_attachment.py`, so the launch gate left the same-candidate evidence-attachment requirement implied by the older product queue closure instead of closing it directly here.",
    "    - `docs/project/RELEASE.md` now also treats `Canonical Final Public Tag Evidence Attachment` as the canonical owner for this exact GA child, `docs/CONTRIBUTING.md` routes contributor-facing final tag-attachment edits through that same owner, and `scripts/checks/release/check_release_tag_evidence_attachment.py` now requires this checked GA line too so `make check-release-tag-evidence-attachment` closes the launch-gate tag-attachment lane itself instead of leaving it implied by the product queue.",
    "    - Focused verification `make check-release-tag-evidence-attachment` passed on the current commit, which closes this child and leaves the next active child in document order as `current final public GA tag stays blocked until declared candidate gates, final GA review handoff, and tag-evidence attachment are already green on the same candidate lane`.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Only tag public GA once evidence is attached and reviewed",
    "  - [x] define the review step that must happen before a public GA tag is allowed",
    "  - [x] require evidence attachment before the final public tag action",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining blocker was governance-only rather than another compiler/runtime defect: the release-governance owner already fixed the exact final public tag attachment lane in `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, and `scripts/checks/release/check_release_tag_evidence_attachment.py`, but the Stage 9 product queue still left this same child open with no exact closure note tying it to that executable proof path.",
    "    - `docs/project/RELEASE.md` already owns `Canonical Final Public Tag Evidence Attachment`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` exposes `make check-release-tag-evidence-attachment`, and `scripts/checks/release/check_release_tag_evidence_attachment.py` now also requires this exact Stage 9 product child so the product queue cannot drift behind the maintained GA-tag evidence-attachment lane.",
    "    - Focused verification `make check-release-tag-evidence-attachment` passed on the current commit, which closes this child, closes the parent `Only tag public GA once evidence is attached and reviewed`, and leaves the next active child in document order as `verify README reflects the final candidate maturity/state`.",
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
            failures.append(f"missing Makefile tag-evidence-attachment line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release tag-evidence-attachment line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing tag-evidence-attachment line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate tag-evidence-attachment line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo tag-evidence-attachment line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
