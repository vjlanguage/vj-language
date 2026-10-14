#!/usr/bin/env python3
"""
Lock the Stage 9 maintainer pre-tag evidence synchronization child to one
explicit aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-pre-tag-evidence-sync:",
    "\t@$(MAKE) check-release-pre-tag-evidence-requirements",
    "\t@$(MAKE) check-release-candidate-evidence-bundle",
    "\t@$(MAKE) check-release-final-ga-review-step",
    "\t@python3 scripts/checks/release/check_release_pre_tag_evidence_sync.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Maintainer Pre-Tag Evidence Synchronization",
    "Use this block as the single release-governance owner for the Stage 9 product child `the Stage 9 queue keeps maintainer pre-tag evidence requirements synchronized with the candidate evidence archive and the final GA review handoff`.",
    "The canonical closure proof for that child is `make check-release-pre-tag-evidence-sync`.",
    "That aggregate lane must rerun `make check-release-pre-tag-evidence-requirements`, `make check-release-candidate-evidence-bundle`, and `make check-release-final-ga-review-step` together so the same current candidate lane keeps one explicit pre-tag evidence answer, one stable candidate evidence archive, and one completed final GA review handoff before tagging continues.",
    "Treat `Canonical Maintainer Pre-Tag Evidence Requirements`, `Canonical Candidate Evidence Bundle Archive`, and `Canonical Final GA Evidence Review Step` as downstream focused owners for this child rather than letting those lanes drift independently.",
    "Run `make check-release-pre-tag-evidence-sync` after editing this section, candidate evidence archive wording, final-GA review wording, the approval-facing release checklist bullets, or contributor-facing wording about how maintainer pre-tag evidence stays synchronized on the same candidate lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-pre-tag-evidence-sync` after editing Stage 9 release-governance docs, candidate evidence archive wording, final-GA review wording, the approval-facing release checklist bullets, or contributor-facing wording about how maintainer pre-tag evidence stays synchronized on the same candidate lane.",
    "- Treat `docs/project/RELEASE.md#canonical-maintainer-pre-tag-evidence-synchronization` as the canonical owner for the Stage 9 product child `the Stage 9 queue keeps maintainer pre-tag evidence requirements synchronized with the candidate evidence archive and the final GA review handoff`: keep `make check-release-pre-tag-evidence-requirements`, `make check-release-candidate-evidence-bundle`, and `make check-release-final-ga-review-step` green together before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "  - [x] maintainers know what evidence is required before tagging",
    "    - [x] the Stage 9 queue keeps maintainer pre-tag evidence requirements synchronized with the candidate evidence archive and the final GA review handoff",
    "      - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained release-governance candidate handoff lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the explicit pre-tag evidence owner, the stable candidate evidence archive, and the final GA review handoff were already green on the same current candidate lane, but this exact product child still had no maintained aggregate proof tying those lanes together.",
    "      - `docs/project/RELEASE.md` now adds `Canonical Maintainer Pre-Tag Evidence Synchronization`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-pre-tag-evidence-sync`, and new focused checker `scripts/checks/release/check_release_pre_tag_evidence_sync.py` now keeps `make check-release-pre-tag-evidence-requirements`, `make check-release-candidate-evidence-bundle`, and `make check-release-final-ga-review-step` green together so this child and parent cannot drift behind the already-maintained release-governance lanes.",
    "      - Focused verification `make check-release-pre-tag-evidence-sync` passed on the current commit, which closes this child, closes the parent `maintainers know what evidence is required before tagging`, and leaves the next active item in document order as `Create a candidate release branch procedure for Beta, RC, and GA`.",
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

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile pre-tag-evidence-sync line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release pre-tag-evidence-sync line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing pre-tag-evidence-sync line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo pre-tag-evidence-sync line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
