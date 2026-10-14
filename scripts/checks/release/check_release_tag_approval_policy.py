#!/usr/bin/env python3
"""
Lock the Stage 9 tag-approval authority and approver-facing review checklist to
one focused combined proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Treat `make check-release-tag-approval` as the focused combined proof lane for this Stage 9 child: it must rerun both the tag-approval-authority and tag-approval-review-evidence checks before release governance can claim that approval authority plus the approver-facing review checklist are explicit for the current candidate lane.",
    "Run `make check-release-tag-approval` after editing either canonical tag-approval section, the approval-facing release checklist bullets, or contributor-facing tagging-governance wording so this combined approval lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-tag-approval` after editing either Stage 9 tag-approval owner section, the approval-facing release checklist bullets, or contributor-facing tagging-governance wording.",
    "- Treat `make check-release-tag-approval` as the focused combined proof lane for the current Stage 9 governance child: it must stay green before the release queue can claim that both the project-maintainer approval authority and the approver-facing minimum review checklist are explicit on the same candidate lane.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-tag-approval:",
    "\t@$(MAKE) check-release-tag-approval-authority",
    "\t@$(MAKE) check-release-tag-approval-review-evidence",
    "\t@python3 scripts/checks/release/check_release_tag_approval_policy.py",
)

REQUIRED_STAGE9_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Define tagging authority and evidence requirements for release approval",
    "  - [x] define who may approve tags",
    "  - [x] define the minimum evidence they must review before approval",
)

REQUIRED_STAGE9_GA_LINES: tuple[str, ...] = (
    "- [x] Define who can approve a public tag and what evidence they must review",
    "  - [x] current candidate tag approval authority remains explicit and maintainer-owned",
    "  - [x] current candidate approver review bundle stays explicit on the same candidate identity",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in the maintained release-governance owner lane and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-tag-approval-authority` already kept the same candidate tag-approval authority explicit on the current candidate lane, and the checked product child `define who may approve tags` was already closed on that same maintainer-owned approval surface.",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in the maintained release-governance owner lane and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-tag-approval-review-evidence` already kept the same-candidate approver review bundle explicit on the current candidate lane, and the checked product child `define the minimum evidence they must review before approval` was already closed on that same approval-facing evidence surface.",
    "  - The remaining blocker was only stale GA launch-gate ownership: this exact parent still remained unchecked even though both written child checkboxes were already closed on the maintained no-stress proof lanes `make check-release-tag-approval-authority` and `make check-release-tag-approval-review-evidence`.",
    "  - `scripts/checks/release/check_release_tag_approval_policy.py` now keeps this exact GA parent tied to those two maintained child proofs so the launch gate cannot drift open behind already-green owner lanes. Focused verification `make check-release-tag-approval` passed on the current commit, which closes this parent and leaves the next active item in document order as `candidate release checklist is runnable from docs`.",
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
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    stage9_product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile tag-approval aggregate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release tag-approval aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing tag-approval aggregate line: {line}")

    for line in REQUIRED_STAGE9_PRODUCT_LINES:
        print(f"required_stage9_product={line}")
        if line not in stage9_product_text:
            failures.append(f"missing Stage 9 product tag-approval closure line: {line}")

    for line in REQUIRED_STAGE9_GA_LINES:
        print(f"required_stage9_ga={line}")
        if line not in stage9_ga_text:
            failures.append(f"missing Stage 9 GA tag-approval closure line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
