#!/usr/bin/env python3
"""
Lock the Stage 9 product proof that changelog, version strings, and release
notes all stay on the same current candidate release identity.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Changelog/Version/Release-Notes Identity Proof",
    "Use this section as the single release-governance owner for the Stage 9 product child `verify changelog/version strings/release notes all match that same identity`.",
    "The canonical closure proof for that child is `make check-release-candidate-changelog-version-notes-identity`.",
    "That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-changelog-notes-maturity` together so the current compiled/built version strings, the checked-in `CHANGELOG.md` current release entry, and the checked-in `VERSION-NOTES.md` pair all keep reusing the same current `<release-identity>` instead of drifting into separate candidate lines or ad-hoc release-notes text.",
    "Treat `Canonical Version Consistency Checks` and `Current Release Notes Truth Surface` as downstream focused owners for the compiled/mirrored version lane and the checked-in release-notes lane. This aggregate lane closes only the changelog/version/release-notes identity child itself; it does not replace the separate candidate branch/tag identity lane.",
    "Run `make check-release-candidate-changelog-version-notes-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, release-procedure wording, or contributor-facing claims about how the current candidate release identity is reflected across changelog/version/release-notes surfaces.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-changelog-version-notes-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, release-procedure wording, or contributor-facing claims about how the current candidate release identity is reflected across changelog/version/release-notes surfaces.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-changelogversionrelease-notes-identity-proof` as the canonical owner for the Stage 9 product child `verify changelog/version strings/release notes all match that same identity`: keep the compiled/built version strings, the current changelog release entry, and the checked-in `VERSION-NOTES.md` pair green together on one current candidate `<release-identity>` lane.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] verify changelog/version strings/release notes all match that same identity",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the canonical source-layer release identity was already aligned on `v1.0.0-beta.1`, while the current built/bound version-consistency lane plus the checked-in changelog/release-notes maturity lane were already green in isolation on the maintained release-governance surface.",
    "    - The remaining blocker was only stale product-queue ownership: this child still lacked one exact closure lane that forced the current compiled/built version strings, the checked-in `CHANGELOG.md` release entry, and the checked-in `VERSION-NOTES.md` pair to reuse the same intended `<release-identity>` contract on one proof path instead of relying on separate owner sections and loop memory.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Candidate Changelog/Version/Release-Notes Identity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-changelog-version-notes-identity`, and new focused checker `scripts/checks/release/check_release_candidate_changelog_version_notes_identity.py` now keeps `make check-release-version-consistency` and `make check-release-changelog-notes-maturity` green together so changelog/version/release-notes identity stays on one current candidate lane.",
    "    - Focused verification `make check-release-candidate-changelog-version-notes-identity` passed on the current commit, which closes this child and leaves the next active child in document order as `choose the stable archive location for release evidence`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-candidate-changelog-version-notes-identity:",
        "\t@$(MAKE) check-release-version-consistency",
        "\t@$(MAKE) check-release-changelog-notes-maturity",
        "\t@python3 scripts/checks/release/check_release_candidate_changelog_version_notes_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-changelog-version-notes-identity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-changelog-version-notes-identity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-changelog-version-notes-identity line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-changelog-version-notes-identity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
