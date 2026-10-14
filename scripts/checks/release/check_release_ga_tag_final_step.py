#!/usr/bin/env python3
"""
Lock the final GA tag lane to already-green candidate validation, review, and
evidence-attachment owners.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-ga-tag-final-step:",
    "\t@$(MAKE) check-release-candidate-declared-gates",
    "\t@$(MAKE) check-release-final-ga-review-step",
    "\t@$(MAKE) check-release-tag-evidence-attachment",
    "\t@python3 scripts/checks/release/check_release_ga_tag_final_step.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Tag Final-Step Proof",
    "Use this block as the single release-governance owner for proving that the final public Stage 9 GA tag is only the last step on an already-validated candidate lane, not the start of validation.",
    "Before `Release Procedure -> Step 6: Create Tag` may create or push the final stable `<release-identity>` tag, all of these same-candidate prerequisite lanes must already be green together:",
    "- declared candidate gates are already green: `make check-release-candidate-declared-gates`",
    "- the final GA review handoff is already complete: `make check-release-final-ga-review-step`",
    "- the final public tag action already has the required evidence attachments: `make check-release-tag-evidence-attachment`",
    "Treat `Canonical Candidate Declared Gates Proof`, `Canonical Final GA Evidence Review Step`, and `Canonical Final Public Tag Evidence Attachment` as the downstream prerequisite owners for this lane. This section owns the aggregate rule that `git tag` and `git push origin <release-identity>` happen only after those validation lanes are already complete on the same candidate identity.",
    "Run `make check-release-ga-tag-final-step` after editing this section, `Release Procedure -> Step 6: Create Tag`, candidate-gate wording, final-GA review wording, final public tag-attachment wording, or contributor-facing guidance about the GA tag being the last step.",
    "Before a public GA tag is created, rerun the aggregate final-step proof so tagging remains a terminal action on an already-validated candidate lane:",
    "make check-release-ga-tag-final-step",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-tag-final-step` after editing Stage 9 release-governance docs, `Release Procedure -> Step 6: Create Tag`, candidate-gate wording, final-GA review wording, final public tag-attachment wording, or contributor-facing guidance about the GA tag being the last step.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-tag-final-step-proof` as the canonical owner for the Stage 9 product child `keep one aggregate proof that the final GA tag only happens after the candidate, review, and attachment lanes are already green`: keep `make check-release-candidate-declared-gates`, `make check-release-final-ga-review-step`, and `make check-release-tag-evidence-attachment` green together before treating the final public GA tag as anything other than the last action on the same candidate identity.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-tag-final-step-proof` as the canonical owner for the Stage 9 GA launch-gate child `current final public GA tag stays blocked until declared candidate gates, final GA review handoff, and tag-evidence attachment are already green on the same candidate lane`: keep `make check-release-candidate-declared-gates`, `make check-release-final-ga-review-step`, and `make check-release-tag-evidence-attachment` green together before treating that GA child as closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] GA tag is the final step, not the start of validation",
    "  - [x] keep one aggregate proof that the final GA tag only happens after the candidate, review, and attachment lanes are already green",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the canonical release identity, candidate branch/tag source lane, and current built binary identity were already aligned on the same maintained release-governance surface; the remaining blocker was governance-only rather than another compiler/runtime defect.",
    "    - The release owners already kept the declared candidate gates, the final GA review handoff, and the final public tag evidence-attachment lane green in isolation, but this exact Stage 9 product umbrella still had no smallest child checkbox or aggregate proof lane showing that the public GA tag itself only happens after those prerequisites are already complete on the same candidate identity.",
    "    - `docs/project/RELEASE.md` now adds `Canonical GA Tag Final-Step Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-tag-final-step`, and new focused checker `scripts/checks/release/check_release_ga_tag_final_step.py` now keeps `make check-release-candidate-declared-gates`, `make check-release-final-ga-review-step`, and `make check-release-tag-evidence-attachment` green together so the final public GA tag stays an explicit terminal action instead of becoming the start of validation.",
    "    - Focused verification `make check-release-ga-tag-final-step` passed on the current commit, which closes this child and the parent `GA tag is the final step, not the start of validation`.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "  - [x] current final public GA tag stays blocked until declared candidate gates, final GA review handoff, and tag-evidence attachment are already green on the same candidate lane",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance owner lane and ruled out because the checked-in release identity plus canonical CLI release identity already remained aligned on `v1.0.0-beta.1`, while the maintained declared candidate-gates lane, final GA review handoff lane, and final public tag evidence-attachment lane were already green together on the same validated RC candidate lane.",
    "    - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the final public GA tag block back to `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, and `scripts/checks/release/check_release_ga_tag_final_step.py`, so the launch gate left the aggregate same-candidate final-tag rule implied by the product queue instead of closing it directly here.",
    "    - `docs/project/RELEASE.md` now also treats `Canonical GA Tag Final-Step Proof` as the canonical owner for this exact GA child, `docs/CONTRIBUTING.md` routes contributor-facing GA final-tag-step edits through that same owner, and `scripts/checks/release/check_release_ga_tag_final_step.py` now requires this exact checked GA child too so `make check-release-ga-tag-final-step` closes the launch-gate final-tag lane itself instead of leaving it implied by the product queue.",
    "    - Focused verification `make check-release-ga-tag-final-step` passed on the current commit, which closes this child and the parent `GA tag is the final output of validation, not the start of it`.",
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
            failures.append(f"missing Makefile ga-tag-final-step line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release ga-tag-final-step line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing ga-tag-final-step line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo ga-tag-final-step line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate final-tag line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
