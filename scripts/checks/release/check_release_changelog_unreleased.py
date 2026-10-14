#!/usr/bin/env python3
"""
Lock the Stage 9 changelog so the active Unreleased lane stays separate from
historical backfill notes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Changelog Unreleased Boundary",
    "Use this section as the single owner for the Stage 9 product child `active Unreleased lane stays separate from archival backfill and secondary changelog mirrors`.",
    "Use this section as the single owner for the Stage 9 GA child `active Unreleased lane stays separate from archival backfill and secondary changelog mirrors`.",
    "At Stage 9, `CHANGELOG.md` must keep `Unreleased` as one coherent active line for the next post-`v1.0.0-beta.1` release work only.",
    "The repository-root `CHANGELOG.md` is the only current changelog owner for that active line; `docs/project/CHANGELOG.md` is archive/reference only and must not carry its own live `Unreleased` lane.",
    "Do not use `Unreleased` as a dumping ground for recovered older milestones, historical backfill, or retrospective imports that predate the current unreleased line.",
    "Recovered older changelog material must live under a clearly historical backfill heading in `CHANGELOG.md`, separate from the active `Unreleased` section, so readers can tell which notes still belong to the current release lane.",
    "If there is no coherent checked-in post-`v1.0.0-beta.1` release line yet, keep `Unreleased` explicitly empty except for that scope note; once that line is assembled, record only its release-facing changes there instead of mixing in unrelated historical entries.",
    "Run `make check-release-changelog-unreleased` after editing `CHANGELOG.md` or this owner section so the active unreleased lane stays separate from archived backfill notes.",
)

REQUIRED_CHANGELOG_LINES: tuple[str, ...] = (
    "## [Unreleased]",
    "### Current Stage 9 Working Line",
    "- Keep this section limited to the next unreleased follow-up line after `v1.0.0-beta.1`.",
    "- Do not backfill older implementation history, archived milestones, or retrospective note dumps into `Unreleased`.",
    "- Move historical imports and recovered pre-changelog notes into the dedicated historical backfill section below instead of mixing them with active release-line changes.",
    "### Changed",
    "- The maintained project implementation and public embedding surface are now",
    "  C++20-only. Downstream embedders must compile against the `.hpp` API and use",
    "  the documented C++20 views, ownership guards, and typed adapters. See the",
    "  [C++20 embedding guide](docs/api/cpp20-embedding.md) and the",
    "  [migration matrix](docs/plan/cpp20-native-source-purge-matrix.md) for the",
    "  breaking-change boundary and remaining release gates.",
    "## [Historical Backfill Before v0.2.0-beta.1]",
    "This section is archived backfill for older recovered project history. It is not the active unreleased Stage 9 change line.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-changelog-unreleased` after editing `CHANGELOG.md`, `docs/project/CHANGELOG.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the active changelog lane versus archival backfill.",
    "- Treat `docs/project/RELEASE.md#changelog-unreleased-boundary` as the canonical owner for the Stage 9 product child `active Unreleased lane stays separate from archival backfill and secondary changelog mirrors` and the Stage 9 GA child with the same text: keep the root `CHANGELOG.md` as the only live `Unreleased` owner, keep archival backfill out of that active lane, and keep `docs/project/CHANGELOG.md` as archive/reference only before those child checkboxes are considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] changelog structure is credible for public release consumption",
    "  - [x] active `Unreleased` lane stays separate from archival backfill and secondary changelog mirrors",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the shipped CLI identity already remained `v1.0.0-beta.1` on the checked-in source lane; the remaining blocker was not another compiler/runtime defect but that this product item still had no exact child owning the live `Unreleased` versus archival-backfill boundary already enforced on the changelog surfaces.",
    "    - `docs/project/RELEASE.md` now makes `Changelog Unreleased Boundary` the explicit owner for this exact product child, `docs/CONTRIBUTING.md` routes contributor-facing changelog-structure edits through that owner, and `scripts/checks/release/check_release_changelog_unreleased.py` now requires this Stage 9 product child to stay closed against the same root-changelog/archive-pointer proof lane. Focused verification `make check-release-changelog-unreleased` passed on the current commit, which closes this child and leaves the next active child in document order as `current release entry and \\`VERSION-NOTES.md\\` stay reusable as the checked-in release-notes pair for the same prerelease identity`.",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] Ensure the changelog is credible for public release consumption",
    "  - [x] active `Unreleased` lane stays separate from archival backfill and secondary changelog mirrors",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source-layer release identity and shipped CLI identity already remained `v1.0.0-beta.1`, while the maintained `Unreleased` boundary lane was already green on the same source/build owner path. The remaining blocker was not another compiler/runtime defect but stale GA launch-gate ownership: this changelog-credibility umbrella had no exact written child tying the live `Unreleased` boundary back to the same maintained proof lane already used on the checked-in changelog surfaces. `docs/project/RELEASE.md` now treats `Changelog Unreleased Boundary` as the canonical owner for this exact GA child too, `docs/CONTRIBUTING.md` routes contributor-facing GA changelog-boundary edits through that owner, and `scripts/checks/release/check_release_changelog_unreleased.py` now requires this exact GA child to stay closed against the same root-changelog/archive-pointer proof lane. Focused verification `make check-release-changelog-unreleased` passed on the current commit, which closes this child and leaves the next active child in document order as `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`.",
    "  - [x] current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity",
)

FORBIDDEN_CHANGELOG_LINES: tuple[str, ...] = (
    "## [Previous Development History]",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    changelog_text = (repo_root / "CHANGELOG.md").read_text(encoding="utf-8", errors="ignore")
    docs_changelog_text = (repo_root / "docs/project/CHANGELOG.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing changelog-unreleased owner line: {line}")

    required_make_lines = (
        "check-release-changelog-unreleased:",
        "\t@python3 scripts/checks/release/check_release_changelog_unreleased.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile changelog-unreleased line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing changelog-unreleased line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo changelog-unreleased line: {line}")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate changelog-unreleased line: {line}")

    for line in REQUIRED_CHANGELOG_LINES:
        print(f"required_changelog={line}")
        if line not in changelog_text:
            failures.append(f"missing changelog unreleased-boundary line: {line}")

    for line in FORBIDDEN_CHANGELOG_LINES:
        print(f"forbidden_changelog={line}")
        if line in changelog_text:
            failures.append(f"forbidden stale changelog structure still present: {line}")

    unreleased_pos = changelog_text.find("## [Unreleased]")
    historical_pos = changelog_text.find("## [Historical Backfill Before v0.2.0-beta.1]")
    current_release_pos = changelog_text.find("## [v1.0.0-beta.1] - 2026-08-23")
    if unreleased_pos == -1:
        failures.append("could not locate Unreleased section")
    if historical_pos == -1:
        failures.append("could not locate historical backfill section")
    if current_release_pos == -1:
        failures.append("could not locate current release heading")
    if unreleased_pos != -1 and historical_pos != -1 and unreleased_pos > historical_pos:
        failures.append("Unreleased section must appear before the historical backfill section")
    if current_release_pos != -1 and unreleased_pos != -1 and current_release_pos > unreleased_pos:
        failures.append("current release heading must stay above the active Unreleased section")

    required_docs_changelog_lines = (
        "# Archived Project Changelog Note",
        "This file is a historical archive pointer only.",
        "Treat the repository-root `CHANGELOG.md` as the single current changelog and",
        "Do not add or maintain a second `Unreleased` section here.",
    )
    for line in required_docs_changelog_lines:
        print(f"required_docs_changelog={line}")
        if line not in docs_changelog_text:
            failures.append(f"missing archived docs/project/CHANGELOG.md line: {line}")

    forbidden_docs_changelog_lines = (
        "## [Unreleased]",
        "### Added",
        "### Fixed",
        "### Changed",
    )
    for line in forbidden_docs_changelog_lines:
        print(f"forbidden_docs_changelog={line}")
        if line in docs_changelog_text:
            failures.append(f"legacy docs/project/CHANGELOG.md still competes with root changelog: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
