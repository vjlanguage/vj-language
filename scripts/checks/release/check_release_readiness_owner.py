#!/usr/bin/env python3
"""
Lock the canonical Stage 9 release-readiness document path.

This focused checker keeps the current release-truth path explicit so README,
stage queues, and release/governance docs do not drift into parallel top-level
status owners.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-readiness-owner:",
    "\t@python3 scripts/checks/release/check_release_readiness_owner.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Readiness Owner",
    "For Stage 9, the canonical release-readiness document path is `docs/project/RELEASE.md`.",
    "Use this document as the single current top-level owner for public release-readiness truth; narrower docs may define queue details or subsystem-specific gates, but they should route current release-status readers back here instead of competing with it.",
    "README, FAQ, stage overviews, release-governance docs, and other contributor-facing status surfaces should either quote the relevant owner sections below or point back to this document path.",
    "Run `make check-release-readiness-owner` after editing this section, `docs/README.md`, or `docs/stages/stage9-product-release-todo.md` so the canonical Stage 9 release-readiness path stays explicit.",
)

REQUIRED_DOCS_INDEX_LINES: tuple[str, ...] = (
    "- [project/RELEASE.md](project/RELEASE.md) - Canonical Stage 9 release-readiness owner",
    "- [project/RELEASE.md](project/RELEASE.md)",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] pick the canonical release-readiness document path",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the lack of one explicit top-level current-truth path across the release-owner docs. `docs/project/RELEASE.md` is now declared as the canonical Stage 9 release-readiness document path, `docs/README.md` now surfaces it as the primary release-status entrypoint, and `scripts/checks/release/check_release_readiness_owner.py` plus `Makefile` target `check-release-readiness-owner` now keep that owner path executable. This closes the first child checkbox; the next active child in document order is `define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence`.",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "  - [x] `docs/project/RELEASE.md` stays the single current Stage 9 release-readiness owner path",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the current source/build release identity already remained aligned on `v1.0.0-beta.1`; there was no language/runtime defect behind this gate item.",
    "    - The remaining blocker was stale GA launch-gate ownership only: the canonical owner path already existed and was already executable through `docs/project/RELEASE.md`, `docs/README.md`, `Makefile`, and `scripts/checks/release/check_release_readiness_owner.py`, but this GA umbrella still had no exact child binding that maintained owner lane back into the launch gate.",
    "    - `docs/stages/stage9-ga-launch-gate.md` now splits this umbrella into exact child checkboxes, and `scripts/checks/release/check_release_readiness_owner.py` now requires this exact GA child too so `make check-release-readiness-owner` closes the same maintained owner-path proof lane on the GA gate instead of only on the broader product queue. Focused verification `make check-release-readiness-owner` passed on the current commit, which closes this child and leaves the next active child in document order as `the release-readiness owner keeps the fixed five-dimension summary contract: current blockers, current maturity, supported surfaces, pending gates, latest evidence`.",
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
    docs_index_text = (repo_root / "docs/README.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-readiness-owner line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release-readiness owner line: {line}")

    for line in REQUIRED_DOCS_INDEX_LINES:
        print(f"required_docs_index={line}")
        if line not in docs_index_text:
            failures.append(f"missing docs index release-readiness line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 release-readiness-owner line: {line}")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA launch-gate release-readiness-owner line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
