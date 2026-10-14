#!/usr/bin/env python3
"""
Lock the Stage 9 product parent for reviewed-and-attached GA tagging to one
explicit aggregate owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-ga-tag-review-attachment:",
    "\t@$(MAKE) check-release-final-ga-review-step",
    "\t@$(MAKE) check-release-tag-evidence-attachment",
    "\t@python3 scripts/checks/release/check_release_ga_tag_review_attachment.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Tag Review-And-Attachment Proof",
    "Use this block as the single release-governance owner for the Stage 9 product parent `Only tag public GA once evidence is attached and reviewed`.",
    "The canonical closure proof for that parent is `make check-release-ga-tag-review-attachment`.",
    "That aggregate lane must rerun `make check-release-final-ga-review-step` and `make check-release-tag-evidence-attachment` together so the final public GA tag stays blocked until the same candidate lane has both the explicit maintainer review handoff and the exact evidence attachments already complete.",
    "Run `make check-release-ga-tag-review-attachment` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing wording about reviewed-and-attached public GA tagging so this parent lane stays executable.",
    "Treat `Canonical Final GA Evidence Review Step` and `Canonical Final Public Tag Evidence Attachment` as downstream child owners of this parent lane rather than substitute closure on their own.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-tag-review-attachment` after editing Stage 9 release-governance docs, `Release Procedure -> Step 6: Create Tag`, reviewed-and-attached public-GA tagging wording, or contributor-facing guidance about when the final public GA tag may proceed.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-tag-review-and-attachment-proof` as the canonical owner for the Stage 9 product parent `Only tag public GA once evidence is attached and reviewed`: keep `make check-release-final-ga-review-step` and `make check-release-tag-evidence-attachment` green together before treating the final public GA tag as allowed to continue on the same candidate identity.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Only tag public GA once evidence is attached and reviewed",
    "  - [x] define the review step that must happen before a public GA tag is allowed",
    "  - [x] require evidence attachment before the final public tag action",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the canonical release identity plus the shipped CLI identity still remained aligned on `v1.0.0-beta.1`, while the two focused child owner lanes for final-GA review and final public tag evidence attachment were already green on the maintained release-governance surface. The remaining blocker was only stale Stage 9 parent closure shape: both written child checkboxes were already closed, but this parent still lacked one aggregate proof lane forcing reviewed-and-attached public GA tagging to stay executable on the same candidate identity instead of being implied by separate child notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical GA Tag Review-And-Attachment Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-tag-review-attachment`, and new focused checker `scripts/checks/release/check_release_ga_tag_review_attachment.py` now keeps `make check-release-final-ga-review-step` and `make check-release-tag-evidence-attachment` green together so this parent cannot drift behind the already-closed child lanes.",
    "  - Focused verification `make check-release-ga-tag-review-attachment` passed on the current commit, which closes this parent and leaves the next active child in document order as `verify canonical CLI driver docs point to `src/main.cpp``.",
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
            failures.append(f"missing Makefile ga-tag-review-attachment line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release ga-tag-review-attachment line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing ga-tag-review-attachment line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo ga-tag-review-attachment line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
