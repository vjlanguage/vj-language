#!/usr/bin/env python3
"""
Lock the Stage 7 maturity/certification wording back to the canonical Stage 9
release-readiness owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-truth-source-link:",
    "\t@python3 scripts/checks/release/check_release_stage7_truth_source_link.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Current Public Maturity Model",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "README, FAQ, stage docs, and Express docs should either quote this maturity-model wording directly or route readers back to this section as the canonical owner for public maturity-model language.",
)

REQUIRED_STAGE7_OWNER_LINE = (
    "Use [docs/project/RELEASE.md#current-public-maturity-model]"
    "(../project/RELEASE.md#current-public-maturity-model) as the canonical owner "
    "for current public maturity and release-certification wording."
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] link that wording back to the current release-readiness truth source",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the Stage 7 roadmap surfaces still stated the non-GA-certification boundary without routing that wording back to the canonical Stage 9 release owner. `docs/stages/README.md`, `docs/stages/stage7-todo.md`, and `docs/stages/stage7-production-readiness-assessment.md` now all link their Stage 7 completion wording back to `docs/project/RELEASE.md#current-public-maturity-model`, so readers land on the single current owner for public maturity and release-certification language instead of treating Stage 7 docs as parallel status owners. New focused checker `scripts/checks/release/check_release_stage7_truth_source_link.py` plus `Makefile` target `check-release-stage7-truth-source-link` now keep that Stage 7 truth-source link executable. Focused verification remains `make check-release-stage7-truth-source-link`.",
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
    stage_index_text = (repo_root / "docs/stages/README.md").read_text(encoding="utf-8", errors="ignore")
    stage7_todo_text = (repo_root / "docs/stages/stage7-todo.md").read_text(encoding="utf-8", errors="ignore")
    stage7_assessment_text = (
        repo_root / "docs/stages/stage7-production-readiness-assessment.md"
    ).read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 truth-source line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release maturity owner line: {line}")

    for label, text in (
        ("docs/stages/README.md", stage_index_text),
        ("docs/stages/stage7-todo.md", stage7_todo_text),
        ("docs/stages/stage7-production-readiness-assessment.md", stage7_assessment_text),
    ):
        print(f"required_stage7_owner={label}:{REQUIRED_STAGE7_OWNER_LINE}")
        if REQUIRED_STAGE7_OWNER_LINE not in text:
            failures.append(f"missing Stage 7 truth-source owner line in {label}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 truth-source link line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
