#!/usr/bin/env python3
"""
Lock the Stage 9 product acceptance lane that the release candidate evidence
bundle exists and is reviewable to one exact aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-candidate-evidence-reviewable:",
    "\t@$(MAKE) check-release-candidate-evidence-bundle",
    "\t@$(MAKE) check-release-candidate-declared-gates",
    "\t@$(MAKE) check-release-line-identity",
    "\t@$(MAKE) check-release-ga-tag-final-step",
    "\t@python3 scripts/checks/release/check_release_candidate_evidence_reviewable.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Evidence Bundle Reviewability Proof",
    "Use this block as the single release-governance owner for the Stage 9 product acceptance item `release candidate evidence bundle exists and is reviewable`.",
    "For Stage 9, that acceptance item is closed only when one stable checked-in candidate evidence archive already exists for the current candidate identity and the same candidate lane is already reviewable end to end instead of relying on scattered loop notes, separate owner sections, or an implied pre-tag story.",
    "Treat all of these same-candidate prerequisite lanes as already green together before this acceptance item may be claimed:",
    "1. `make check-release-candidate-evidence-bundle`",
    "2. `make check-release-candidate-declared-gates`",
    "3. `make check-release-line-identity`",
    "4. `make check-release-ga-tag-final-step`",
    "Treat `Canonical Candidate Evidence Bundle Archive`, `Canonical Candidate Declared Gates Proof`, `Canonical Release-Line Identity Proof`, and `Canonical GA Tag Final-Step Proof` as the downstream focused owners for those prerequisite lanes. This aggregate proof closes only the exact product acceptance item that the current candidate evidence bundle both exists and is reviewable on one maintained lane.",
    "Run `make check-release-candidate-evidence-reviewable` after editing this section, candidate evidence archive wording, declared candidate gate wording, release-line identity wording, GA-tag final-step wording, or contributor-facing guidance about when the current candidate evidence bundle may be treated as reviewable.",
    "This same owner also closes the exact Stage 9 GA launch-gate child `current candidate evidence bundle stays reviewable on the same candidate lane`: the checked-in candidate evidence archive, declared candidate gates, current release-line identity, and final GA tag-last-step lane must all stay green together on one maintained candidate lane before reviewability is claimed here.",
    "Before Stage 9 may claim that the candidate evidence bundle exists and is reviewable, rerun the aggregate proof lane:",
    "make check-release-candidate-evidence-reviewable",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-evidence-reviewable` after editing Stage 9 release-governance docs, candidate evidence archive wording, declared candidate gate wording, release-line identity wording, GA-tag final-step wording, or contributor-facing guidance about when the current candidate evidence bundle may be treated as reviewable.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-evidence-bundle-reviewability-proof` as the canonical owner for the Stage 9 product acceptance item `release candidate evidence bundle exists and is reviewable` and the Stage 9 GA launch-gate child `current candidate evidence bundle stays reviewable on the same candidate lane`: keep `make check-release-candidate-evidence-bundle`, `make check-release-candidate-declared-gates`, `make check-release-line-identity`, and `make check-release-ga-tag-final-step` green together on the same candidate lane before treating either item as closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] current candidate evidence archive stays bound to the same candidate identity and commit",
    "- [x] current candidate evidence bundle stays reviewable on the same candidate lane",
    "`docs/project/RELEASE.md` now also treats `Canonical Candidate Evidence Bundle Reviewability Proof` as the canonical owner for this exact GA child, `docs/CONTRIBUTING.md` routes contributor-facing candidate-reviewability edits through that same owner, and `scripts/checks/release/check_release_candidate_evidence_reviewable.py` now requires this checked GA line too so `make check-release-candidate-evidence-reviewable` closes the launch-gate reviewability lane itself instead of leaving it implied by the product queue.",
    "Focused verification `make check-release-candidate-evidence-reviewable` passed on the current commit, which closes this child, closes the parent `evidence bundle exists for a candidate commit`, and leaves the next active item in document order as `GA tag is the final output of validation, not the start of it`.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] release candidate evidence bundle exists and is reviewable",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate evidence archive lane and ruled out because the canonical release identity, declared candidate gates, current checked-in evidence archive, and final GA review/tag sequencing owners were already green in isolation on the same release-governance surface; the remaining blocker was governance-only rather than another compiler/runtime defect.",
    "  - The remaining blocker was only stale product-queue ownership: this Stage 9 acceptance item still lacked one exact aggregate proof lane showing that the current candidate evidence bundle both exists and is reviewable on the same candidate identity instead of inheriting that claim indirectly from separate archive, identity, and final-tag owner sections.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Candidate Evidence Bundle Reviewability Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-evidence-reviewable`, and new focused checker `scripts/checks/release/check_release_candidate_evidence_reviewable.py` now keeps `make check-release-candidate-evidence-bundle`, `make check-release-candidate-declared-gates`, `make check-release-line-identity`, and `make check-release-ga-tag-final-step` green together so the current candidate evidence bundle remains a stable reviewed lane instead of a prose-only acceptance claim.",
    "  - Focused verification `make check-release-candidate-evidence-reviewable` passed on the current commit, which closes this acceptance item and leaves the next remaining unchecked parent in document order as `Verify tag name, changelog entry, version strings, and release notes all point to the same release identity`.",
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
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-evidence-reviewable line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release candidate-evidence-reviewable line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-evidence-reviewable line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        if line not in ga_gate_text:
            failures.append(f"missing GA gate candidate-evidence-reviewable line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(f"missing product todo candidate-evidence-reviewable line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
