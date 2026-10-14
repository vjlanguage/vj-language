#!/usr/bin/env python3
"""
Lock changelog and release-notes maturity/version wording to the current Stage 9 release truth.

This focused Stage 9 check keeps CHANGELOG.md, VERSION-NOTES.md, and the
release-procedure examples in docs/project/RELEASE.md aligned to the current
prerelease identity instead of drifting back to stable-only or ad-hoc release
notes wording.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Identity Consistency",
    "The current Stage 9 release identity is `v1.0.0-beta.1`.",
    "## Current Release Notes Truth Surface",
    "Use this section as the single owner for the Stage 9 product child `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`.",
    "Use this section as the single owner for the Stage 9 GA child `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`.",
    "For the current Stage 9 line, release notes means the checked-in root `CHANGELOG.md` plus `VERSION-NOTES.md`.",
    "Do not substitute an ad-hoc `RELEASE_NOTES.md`, a stable-only tag example, or detached GitHub-release prose as the public release-notes source for the current Stage 9 prerelease line.",
    "Run `make check-release-changelog-notes-maturity` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, or the release-procedure examples below so changelog and release-notes maturity/version wording stays aligned to this owner section.",
)

REQUIRED_CHANGELOG_LINES: tuple[str, ...] = (
    "- Current release maturity: `v1.0.0-beta.1` is a prerelease on the Stage 9 Alpha / early Beta line, not public GA.",
    "- Treat `docs/project/RELEASE.md#release-identity-consistency` as the canonical owner for release status, supported platforms, artifact layout, and prerelease/GA wording.",
)

REQUIRED_VERSION_NOTES_LINES: tuple[str, ...] = (
    "- Release maturity: prerelease on the Stage 9 Alpha / early Beta line - not public GA.",
    "- Canonical release-notes owner: `docs/project/RELEASE.md#release-identity-consistency` for release status, supported platforms, artifact layout, and prerelease/GA wording.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-changelog-notes-maturity` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the checked-in current release-notes pair.",
    "- Treat `docs/project/RELEASE.md#current-release-notes-truth-surface` as the canonical owner for the Stage 9 product child and the Stage 9 GA child `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`: keep the checked-in current release entry in `CHANGELOG.md`, the checked-in root `VERSION-NOTES.md`, and the release-procedure examples aligned on the same current prerelease identity instead of drifting back to stable-only or ad-hoc release-notes wording.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "  - [x] current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the shipped CLI identity already remained `v1.0.0-beta.1` on the checked-in source lane and the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the checked-in current release entry in `CHANGELOG.md`, the root `VERSION-NOTES.md` pair, and the release-procedure examples were already green on the focused release-notes lane, but this exact product child was not yet bound to that owner.",
    "    - `docs/project/RELEASE.md` now makes `Current Release Notes Truth Surface` the explicit owner for this exact product child, `docs/CONTRIBUTING.md` routes contributor-facing checked-in release-notes pair edits through that owner, and `scripts/checks/release/check_release_changelog_notes_maturity.py` now requires this Stage 9 product child to stay closed against the same current release-entry / `VERSION-NOTES.md` proof lane. Focused verification `make check-release-changelog-notes-maturity` passed on the current commit, which closes this child and leaves the parent `changelog structure is credible for public release consumption` as the next active checkbox in document order.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] Ensure the changelog is credible for public release consumption",
    "  - [x] current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source-layer release identity and shipped CLI identity already remained `v1.0.0-beta.1`, while the maintained `CHANGELOG.md` current release entry, root `VERSION-NOTES.md`, and release-procedure examples were already green on the same release-notes owner lane.",
    "    - The remaining blocker was not another compiler/runtime defect but stale GA launch-gate ownership: `docs/project/RELEASE.md#current-release-notes-truth-surface` still named only the product queue child, so this exact GA child remained open even though the checked-in release-notes pair proof was already executable on the maintained source/build path.",
    "    - `docs/project/RELEASE.md` now treats `Current Release Notes Truth Surface` as the canonical owner for this exact GA child too, `docs/CONTRIBUTING.md` routes contributor-facing checked-in release-notes pair edits through that shared owner, and `scripts/checks/release/check_release_changelog_notes_maturity.py` now requires the GA launch-gate child to stay closed against the same current release-entry / `VERSION-NOTES.md` proof lane. Focused verification `make check-release-changelog-notes-maturity` passed on the current commit, which closes this child, closes the parent `Ensure the changelog is credible for public release consumption`, and leaves the next unchecked GA item in document order as `Keep one authoritative release-readiness doc and mark historical docs as archive/reference where needed`.",
)

REQUIRED_RELEASE_EXAMPLE_LINES: tuple[str, ...] = (
    "./scripts/build-release.sh <release-identity>",
    "git checkout -b release/<release-identity>",
    "git push origin release/<release-identity>",
    "git commit -m \"chore: prepare <release-identity> release metadata\"",
    "## [<release-identity>] - YYYY-MM-DD",
    "git tag -a <release-identity> -m \"Release <release-identity>\"",
    "git push origin <release-identity>",
    "3. Select tag `<release-identity>`",
    "4. Title: `VJ Language <release-identity>`",
    "5. Paste changelog content and attach `VERSION-NOTES.md` as the current release-notes body/source",
    "7. If `<release-identity>` is `-alpha.*`, `-beta.*`, or `-rc.*`, mark the GitHub release as a prerelease",
    "gh release create <release-identity> \\",
    "  --title \"VJ Language <release-identity>\" \\",
    "  --notes-file VERSION-NOTES.md \\",
    "git merge release/<release-identity>",
    "git branch -d release/<release-identity>",
    "git push origin --delete release/<release-identity>",
    "git checkout <last-stable-release-identity>",
    "git checkout -b hotfix/<next-patch-release-identity>",
    "git tag -a <next-patch-release-identity> -m \"Hotfix release <next-patch-release-identity>\"",
    "git push origin <next-patch-release-identity>",
    "RELEASE_VERSION=<release-identity>",
    "gh release edit <release-identity> --prerelease",
    "gh release edit <release-identity> --notes \"YANKED: Critical bug. Use <fallback-release-identity> instead.\"",
)

FORBIDDEN_RELEASE_LINES: tuple[str, ...] = (
    "git checkout -b release/v0.2.0",
    "git push origin release/v0.2.0",
    "git commit -m \"chore: bump version to 0.2.0\"",
    "## [0.2.0] - 2026-02-01",
    "git tag -a v0.2.0 -m \"Release v0.2.0\"",
    "git push origin v0.2.0",
    "3. Select tag `v0.2.0`",
    "4. Title: `VJ Language v0.2.0`",
    "gh release create v0.2.0 \\",
    "  --title \"VJ Language v0.2.0\" \\",
    "  --notes-file RELEASE_NOTES.md \\",
    "git merge release/v0.2.0",
    "git branch -d release/v0.2.0",
    "git push origin --delete release/v0.2.0",
    "git checkout v0.2.0",
    "git checkout -b hotfix/v0.2.1",
    "git tag -a v0.2.1 -m \"Hotfix release v0.2.1\"",
    "git push origin v0.2.1",
    "RELEASE_VERSION=v0.2.0",
    "gh release edit v0.2.0 --prerelease",
    "gh release edit v0.2.0 --notes \"⚠️ YANKED: Critical bug. Use v0.1.5 instead.\"",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    changelog_text = (repo_root / "CHANGELOG.md").read_text(encoding="utf-8", errors="ignore")
    version_notes_text = (repo_root / "VERSION-NOTES.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release changelog/notes anchor: {line}")

    identity_match = re.search(
        r"The current Stage 9 release identity is `([^`]+)`\.",
        release_text,
    )
    if not identity_match:
        failures.append("could not extract current release identity from docs/project/RELEASE.md")
        current_identity = None
    else:
        current_identity = identity_match.group(1)
        print(f"release_identity={current_identity}")

    required_make_lines = (
        "check-release-changelog-notes-maturity:",
        "\t@python3 scripts/checks/release/check_release_changelog_notes_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile changelog/release-notes maturity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing changelog/release-notes maturity line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo changelog/release-notes maturity line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing ga gate changelog/release-notes maturity line: {line}")

    for line in REQUIRED_CHANGELOG_LINES:
        print(f"required_changelog={line}")
        if line not in changelog_text:
            failures.append(f"missing changelog maturity line: {line}")

    for line in REQUIRED_VERSION_NOTES_LINES:
        print(f"required_version_notes={line}")
        if line not in version_notes_text:
            failures.append(f"missing VERSION-NOTES maturity line: {line}")

    if current_identity is not None:
        changelog_heading = f"## [{current_identity}] - 2026-08-23"
        version_notes_heading = f"# Version Notes: {current_identity}"
        version_notes_tag = f"- Release tag: `{current_identity}`"
        version_notes_stem = f"- Release identity stem: `vj-{current_identity}-<target>`"
        print(f"required_changelog_heading={changelog_heading}")
        print(f"required_version_notes_heading={version_notes_heading}")
        print(f"required_version_notes_tag={version_notes_tag}")
        print(f"required_version_notes_stem={version_notes_stem}")
        if changelog_heading not in changelog_text:
            failures.append("CHANGELOG current release heading drifted from docs/project/RELEASE.md")
        if version_notes_heading not in version_notes_text:
            failures.append("VERSION-NOTES heading drifted from docs/project/RELEASE.md")
        if version_notes_tag not in version_notes_text:
            failures.append("VERSION-NOTES release tag drifted from docs/project/RELEASE.md")
        if version_notes_stem not in version_notes_text:
            failures.append("VERSION-NOTES release identity stem drifted from docs/project/RELEASE.md")

    for line in REQUIRED_RELEASE_EXAMPLE_LINES:
        print(f"required_release_example={line}")
        if line not in release_text:
            failures.append(f"missing release-procedure maturity line: {line}")

    for line in FORBIDDEN_RELEASE_LINES:
        print(f"forbidden_release={line}")
        if line in release_text:
            failures.append(f"forbidden stale release-procedure line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
