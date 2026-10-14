#!/usr/bin/env python3
"""
Lock public doc truth-source status so README/FAQ/stage/index surfaces stay in
summary/reference lanes instead of competing with the Stage 9 release owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-doc-truth-source-status:",
    "\t@python3 scripts/checks/release/check_release_doc_truth_source_status.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Release Truth-Source Status",
    "Use this section to classify the high-traffic public docs that mention maturity or release status, so they stop competing with the Stage 9 release owner.",
    "| `README.md` | Current summary/entrypoint | Keep this file as the top-level public repo summary, but quote current maturity/release wording from this document and route deeper status questions back here. |",
    "| `docs/README.md` | Current docs index | Keep this file as the documentation landing index, but surface `docs/project/RELEASE.md` as the canonical Stage 9 release-readiness owner instead of acting like a parallel status owner. |",
    "| `docs/guides/FAQ.md` | Current explainer/reference | Keep FAQ answers user-facing, but route release status, version identity, supported platforms, and maturity wording back to this document. |",
    "| `docs/stages/README.md` | Historical/current roadmap index | Keep this file as the stage-history and roadmap overview, but treat stage completion as implementation breadth/history and route public release-readiness truth back to this document. |",
    "| `docs/project/RELEASE.md` | Canonical current owner | This remains the only top-level current owner for Stage 9 release-readiness truth across maturity, release status, supported surfaces, pending gates, and latest evidence. |",
    "Run `make check-release-doc-truth-source-status` after editing this section, `README.md`, `docs/README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, or `docs/stages/stage9-product-release-todo.md` so public truth-source status stays executable.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Current summary/entrypoint only. Treat [docs/project/RELEASE.md](docs/project/RELEASE.md) as the canonical owner for Stage 9 release-readiness truth.",
)

REQUIRED_DOCS_INDEX_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Current docs index only. Use [project/RELEASE.md](project/RELEASE.md) as the canonical owner for Stage 9 release-readiness truth.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Current explainer/reference only. Treat [docs/project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) and [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owners for Stage 9 release status and maturity wording.",
)

REQUIRED_STAGE_INDEX_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Historical/current roadmap index only. Treat stage completion here as implementation breadth/history, and use [docs/project/RELEASE.md](../project/RELEASE.md) as the canonical owner for current Stage 9 release-readiness truth.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] classify README / FAQ / stage docs / release-readiness docs by truth-source status",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the public high-traffic docs still lacked one executable truth-source registry separating summary/index/explainer surfaces from the canonical Stage 9 release owner. `docs/project/RELEASE.md` now adds `Public Release Truth-Source Status`, which classifies `README.md` as the current summary/entrypoint, `docs/README.md` as the current docs index, `docs/guides/FAQ.md` as the current explainer/reference, `docs/stages/README.md` as the historical/current roadmap index, and `docs/project/RELEASE.md` as the only canonical current owner; those docs now also state their own status and route release truth back to `docs/project/RELEASE.md`. New focused checker `scripts/checks/release/check_release_doc_truth_source_status.py` plus `Makefile` target `check-release-doc-truth-source-status` now keep that public truth-source boundary executable. Focused verification remains `make check-release-doc-truth-source-status`, and the next active child in document order is `mark archive/reference docs clearly so they stop competing with current truth sources`.",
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
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    docs_index_text = (repo_root / "docs/README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    stages_index_text = (repo_root / "docs/stages/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release doc truth-source line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release truth-source line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README truth-source line: {line}")

    for line in REQUIRED_DOCS_INDEX_LINES:
        print(f"required_docs_index={line}")
        if line not in docs_index_text:
            failures.append(f"missing docs index truth-source line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ truth-source line: {line}")

    for line in REQUIRED_STAGE_INDEX_LINES:
        print(f"required_stages_index={line}")
        if line not in stages_index_text:
            failures.append(f"missing stages index truth-source line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 truth-source line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
