#!/usr/bin/env python3
"""
Lock the Stage 7 documentation boundary so Stage 7 completion cannot drift back
into sounding like public GA certification.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_STAGE7_BOUNDARY_LINE = (
    "Stage 7 completion reflects implementation breadth and production-hardening "
    "progress, not public GA certification."
)

REQUIRED_RELEASE_ANCHOR_LINES: tuple[str, ...] = (
    "## Current Public Maturity Model",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "  - [x] add explicit wording to Stage docs that Stage 7 completion is not GA certification",
    "New focused checker `scripts/checks/release/check_release_stage7_certification_boundary.py` plus `Makefile` target `check-release-stage7-certification-boundary` now keep that Stage 7 certification boundary executable.",
    "Focused verification remains `make check-release-stage7-certification-boundary`, and the next active child in document order is `link that wording back to the current release-readiness truth source`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    stage_index_text = (repo_root / "docs/stages/README.md").read_text(encoding="utf-8", errors="ignore")
    stage7_todo_text = (repo_root / "docs/stages/stage7-todo.md").read_text(encoding="utf-8", errors="ignore")
    stage7_assessment_text = (
        repo_root / "docs/stages/stage7-production-readiness-assessment.md"
    ).read_text(encoding="utf-8", errors="ignore")
    stage9_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-stage7-certification-boundary:",
        "\t@python3 scripts/checks/release/check_release_stage7_certification_boundary.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 certification line: {line}")

    for line in REQUIRED_RELEASE_ANCHOR_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release maturity anchor: {line}")

    docs_to_check = (
        ("docs/stages/README.md", stage_index_text),
        ("docs/stages/stage7-todo.md", stage7_todo_text),
        ("docs/stages/stage7-production-readiness-assessment.md", stage7_assessment_text),
    )
    for label, text in docs_to_check:
        print(f"required_stage7_boundary={label}:{REQUIRED_STAGE7_BOUNDARY_LINE}")
        if REQUIRED_STAGE7_BOUNDARY_LINE not in text:
            failures.append(f"missing Stage 7 certification boundary line in {label}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_stage9_todo={line}")
        if line not in stage9_todo_text:
            failures.append(f"missing Stage 9 queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
