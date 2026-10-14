#!/usr/bin/env python3
"""
Lock adjacent release-readiness doc status so older release-adjacent docs stay
in reference/archive lanes instead of competing with the current Stage 9 owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-readiness-doc-status:",
    "\t@python3 scripts/checks/release/check_release_readiness_doc_status.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Adjacent Release-Readiness Doc Status",
    "Use this section to keep nearby release/governance docs from drifting back into parallel top-level status owners.",
    "| `docs/project/RELEASE.md` | Canonical current owner | This is the only top-level current release-readiness owner for Stage 9 status, maturity, supported surfaces, pending gates, and latest evidence. |",
    "| `docs/project/VERSIONING.md` | Reference-only | Keep SemVer/prerelease mechanics and version-policy explanation here, but route current Stage 9 release status, release identity, maturity, and gate truth back to this document. |",
    "| `docs/project/CHANGELOG.md` | Archive/reference only | Keep this file as an archive pointer only; the active changelog/release-notes lane stays on the repository-root `CHANGELOG.md`. |",
    "Run `make check-release-readiness-doc-status` after editing this section, `docs/project/VERSIONING.md`, `docs/project/CHANGELOG.md`, or `docs/stages/stage9-product-release-todo.md` so adjacent release docs stay in their canonical/current versus reference/archive lanes.",
)

REQUIRED_VERSIONING_LINES: tuple[str, ...] = (
    "This is a reference document for SemVer rules, prerelease labels, and version-policy examples.",
    "For the current Stage 9 release status, release identity, public maturity wording, and gate truth, treat `docs/project/RELEASE.md` as the canonical owner instead of this file.",
    "Treat [docs/project/RELEASE.md#canonical-release-maturity-terms](RELEASE.md#canonical-release-maturity-terms) as the canonical owner for public Alpha/Beta/RC/GA wording on the current Stage 9 line.",
)

REQUIRED_CHANGELOG_LINES: tuple[str, ...] = (
    "# Archived Project Changelog Note",
    "This file is a historical archive pointer only.",
    "Treat the repository-root `CHANGELOG.md` as the single current changelog and",
    "Do not add or maintain a second `Unreleased` section here.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] mark overlapping older docs as archive/reference so they stop competing as truth sources",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the release-adjacent `docs/project/` surfaces still lacked one executable status contract separating the live Stage 9 owner from older reference/archive docs. `docs/project/RELEASE.md` now adds `Adjacent Release-Readiness Doc Status`, which fixes the canonical/current lane (`docs/project/RELEASE.md`), the reference-only lane (`docs/project/VERSIONING.md`), and the archive/reference-only lane (`docs/project/CHANGELOG.md`) in one place; `docs/project/VERSIONING.md` now explicitly routes current release status, release identity, maturity, and gate truth back to `docs/project/RELEASE.md` instead of reading like a parallel current owner. New focused checker `scripts/checks/release/check_release_readiness_doc_status.py` plus `Makefile` target `check-release-readiness-doc-status` now keep that adjacent-doc truth-source boundary executable. Focused verification remains `make check-release-readiness-doc-status`, and the next active child in document order is `classify README / FAQ / stage docs / release-readiness docs by truth-source status`.",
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
    versioning_text = (repo_root / "docs/project/VERSIONING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    changelog_text = (repo_root / "docs/project/CHANGELOG.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-readiness-doc-status line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release-readiness doc-status line: {line}")

    for line in REQUIRED_VERSIONING_LINES:
        print(f"required_versioning={line}")
        if line not in versioning_text:
            failures.append(f"missing versioning reference-only line: {line}")

    for line in REQUIRED_CHANGELOG_LINES:
        print(f"required_changelog={line}")
        if line not in changelog_text:
            failures.append(f"missing changelog archive/reference line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 release-readiness doc-status line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
