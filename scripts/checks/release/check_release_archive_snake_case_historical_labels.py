#!/usr/bin/env python3
"""
Lock historical-only entrypoint labeling for archive/reference docs that still
preserve pre-GA VJ snake_case snippets.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-archive-snake-case-historical-labels:",
    "\t@python3 scripts/checks/release/check_release_archive_snake_case_historical_labels.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "This downstream child stays open until every inventoried archive/reference doc says clearly at its owning entrypoint that the preserved `snake_case` snippets are historical-only reference material rather than current GA naming guidance.",
    "Run `make check-release-archive-snake-case-historical-labels` after editing this section, any listed archive/reference doc, or the Stage 9 naming-lane historical-label guidance so the downstream entrypoint-labeling lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-archive-snake-case-historical-labels` after editing the archive/reference historical snake_case VJ snippet inventory, any listed archive/reference doc, or the Stage 9 naming-lane historical-label guidance.",
    "- Every inventory-listed archive/reference doc must say at its owning entrypoint that preserved `snake_case` VJ snippets are historical-only reference material and not current GA naming guidance.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "    - [x] archive/reference docs with historical snake_case VJ snippets are explicitly labeled historical-only at their owning entrypoints",
    "      - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the inventoried archive/reference docs still opened like ordinary completed notes even though their preserved VJ `snake_case` snippets are now historical-only context. The owning archived docs now state at the top that those snippets are historical reference material rather than current GA naming guidance, `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` now record that entrypoint-label requirement explicitly, and new focused checker `scripts/checks/release/check_release_archive_snake_case_historical_labels.py` plus `Makefile` target `check-release-archive-snake-case-historical-labels` now keep that archive/reference labeling lane executable. Focused verification `make check-release-archive-snake-case-historical-labels` passed on the current commit, which closes this child checkbox; the next active child in document order is `demo-only, fixture-only, and regression-helper `.vj` snake_case surfaces are quarantined under obviously non-GA paths or labels`.",
)

REQUIRED_DOC_LABEL = (
    "**Truth-Source Status**: Historical archive only. This document preserves pre-GA implementation context, including historical VJ `snake_case` snippet names, and is not current VJ naming guidance. Use `docs/project/RELEASE.md` for Stage 9 release truth and `docs/standards/vj-style-guide.md` for the current VJ naming contract."
)

INVENTORY_FILES: tuple[str, ...] = (
    "docs/completed/bytecode-linker-implementation.md",
    "docs/completed/implementation/exception-handling-ir-implementation.md",
    "docs/completed/implementation/exception-standard-library.md",
    "docs/completed/lambda-completion-analysis.md",
    "docs/completed/phase-g-performance-implementation-plan.md",
    "docs/completed/phase-g1-radix-router-completion-summary.md",
    "docs/completed/phase-g1-radix-router-final.md",
    "docs/completed/phase-g1-radix-router-implementation.md",
    "docs/completed/phase-g3-tls-completion-summary.md",
    "docs/completed/vm-null-to-nan-bug-investigation.md",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile archive historical-label line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release archive historical-label line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing archive historical-label line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 archive historical-label line: {line}")

    for relative_path in INVENTORY_FILES:
        doc_text = (repo_root / relative_path).read_text(encoding="utf-8", errors="ignore")
        print(f"inventory_file={relative_path}")
        if REQUIRED_DOC_LABEL not in doc_text:
            failures.append(f"missing historical-only entrypoint label in {relative_path}")

    if failures:
        return fail(failures)

    print(f"inventory_files={len(INVENTORY_FILES)}")
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
