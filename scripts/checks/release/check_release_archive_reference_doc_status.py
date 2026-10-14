#!/usr/bin/env python3
"""
Lock archive/reference public-doc status so still-linked historical docs do not
compete with the current Stage 9 release owners.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-archive-reference-doc-status:",
    "\t@python3 scripts/checks/release/check_release_archive_reference_doc_status.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Archive/Reference Public Doc Status",
    "Use this section to mark still-linked archive/reference docs clearly, so readers do not mistake them for current Stage 9 release owners.",
    "| `docs/guides/README.md` | Archive/reference only | This is a historical placeholder guide index, not the maintained documentation landing page; use `docs/README.md` for the current docs index and route release-readiness truth back to this document. |",
    "| `docs/express/KNOWN_ISSUES.md` | Archive/reference only | This is a historical Express bug audit log, not the current supported API or blocker owner; use `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, and `docs/stages/stage9c-express-commercial-readiness.md` for current framework contract and open blockers. |",
    "Run `make check-release-archive-reference-doc-status` after editing this section, `docs/guides/README.md`, `docs/express/KNOWN_ISSUES.md`, `docs/README.md`, or `docs/stages/stage9-product-release-todo.md` so archive/reference doc status stays explicit.",
)

REQUIRED_GUIDES_README_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Archive/reference only. This historical placeholder guide index is not the maintained docs landing page; use [../README.md](../README.md) for the current docs index and [../project/RELEASE.md](../project/RELEASE.md) for Stage 9 release-readiness truth.",
    "Archive/reference placeholder only. Many entries below reflect an earlier planned guide map rather than the current maintained docs set.",
    "Use [../README.md](../README.md) for the maintained documentation index.",
    "Use [../project/RELEASE.md](../project/RELEASE.md) for current release status, maturity, and supported-surface truth.",
)

REQUIRED_KNOWN_ISSUES_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Archive/reference only. Treat `docs/express/vj-express-framework.md` and `stdlib/express/README.md` as the current Express contract owners, and treat `docs/stages/stage9c-express-commercial-readiness.md` as the owner for current open Express blockers.",
    "This file is an audit log only. It preserves historical Express bug notes and retired workaround context, but it is not active usage guidance. Use `docs/express/vj-express-framework.md` and `stdlib/express/README.md` for the supported API surface.",
)

REQUIRED_DOCS_INDEX_LINES: tuple[str, ...] = (
    "Historical placeholder index only; prefer this `docs/README.md` page for current navigation.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] mark archive/reference docs clearly so they stop competing with current truth sources",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but still-linked historical docs could still look like maintained current owners. `docs/project/RELEASE.md` now adds `Archive/Reference Public Doc Status`, which explicitly classifies `docs/guides/README.md` as a historical placeholder guide index and `docs/express/KNOWN_ISSUES.md` as a historical Express bug audit log; those docs now also state their own archive/reference status and route readers back to the maintained docs index, current Express contract docs, and the canonical Stage 9 release owner. New focused checker `scripts/checks/release/check_release_archive_reference_doc_status.py` plus `Makefile` target `check-release-archive-reference-doc-status` now keep that archive/reference boundary executable. Focused verification remains `make check-release-archive-reference-doc-status`, and the next active child in document order is `add explicit wording to Stage docs that Stage 7 completion is not GA certification`.",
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
    guides_readme_text = (repo_root / "docs/guides/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    known_issues_text = (repo_root / "docs/express/KNOWN_ISSUES.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    docs_index_text = (repo_root / "docs/README.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile archive/reference doc-status line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release archive/reference doc-status line: {line}")

    for line in REQUIRED_GUIDES_README_LINES:
        print(f"required_guides_readme={line}")
        if line not in guides_readme_text:
            failures.append(f"missing guides README archive/reference line: {line}")

    for line in REQUIRED_KNOWN_ISSUES_LINES:
        print(f"required_known_issues={line}")
        if line not in known_issues_text:
            failures.append(f"missing Express KNOWN_ISSUES archive/reference line: {line}")

    for line in REQUIRED_DOCS_INDEX_LINES:
        print(f"required_docs_index={line}")
        if line not in docs_index_text:
            failures.append(f"missing docs index archive/reference routing line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 archive/reference progress line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
