#!/usr/bin/env python3
"""
Lock the Stage 9 product proof that candidate tag naming, changelog entry,
version strings, and release notes all stay on one current release identity.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Release Identity Proof",
    "Use this section as the single release-governance owner for the Stage 9 product parent `Verify tag name, changelog entry, version strings, and release notes all point to the same release identity`.",
    "The canonical closure proof for that parent is `make check-release-candidate-release-identity`.",
    "That aggregate lane must rerun `make check-release-candidate-branch-tag-identity`, `make check-release-candidate-changelog-version-notes-identity`, and `make check-release-line-identity` together so candidate branch/tag naming, checked-in changelog/version/release-notes surfaces, built binary identity, and published artifact naming all keep reusing the same current `<release-identity>` instead of drifting into separate candidate stories.",
    "Treat `Canonical Candidate Branch/Tag Identity Proof`, `Canonical Candidate Changelog/Version/Release-Notes Identity Proof`, and `Canonical Release-Line Identity Proof` as downstream focused owners for the child lanes. This aggregate lane closes only the exact Stage 9 product parent about candidate release identity alignment.",
    "Run `make check-release-candidate-release-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, Stage 9 release-governance wording about candidate release identity, or contributor-facing claims about how the current release identity is reflected across branches, tags, binaries, changelog, and release notes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-release-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, Stage 9 release-governance wording about candidate release identity, or contributor-facing claims about how the current release identity is reflected across branches, tags, binaries, changelog, and release notes.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-release-identity-proof` as the canonical owner for the Stage 9 product parent `Verify tag name, changelog entry, version strings, and release notes all point to the same release identity`: keep candidate branch/tag naming, checked-in changelog/version/release-notes surfaces, built binary identity, and published artifact naming green together on one current `<release-identity>` lane before that parent is considered closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Verify tag name, changelog entry, version strings, and release notes all point to the same release identity",
    "  - [x] verify candidate tag/branch naming matches the intended release identity",
    "  - [x] verify changelog/version strings/release notes all match that same identity",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance identity lane and ruled out because the candidate branch/tag identity child, the changelog/version/release-notes identity child, and the broader release-line identity child were already green in isolation on the same current `v1.0.0-beta.1` source/build path.",
    "  - The remaining blocker was only stale product-queue ownership: this parent still lacked one aggregate proof lane that forces candidate branch/tag naming, checked-in changelog/version/release-notes surfaces, built binary identity, and published artifact naming to stay on one current `<release-identity>` instead of inheriting that claim indirectly from separate child notes and launch-gate wording.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Candidate Release Identity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-release-identity`, and new focused checker `scripts/checks/release/check_release_candidate_release_identity.py` now keeps `make check-release-candidate-branch-tag-identity`, `make check-release-candidate-changelog-version-notes-identity`, and `make check-release-line-identity` green together so the current candidate release identity stays aligned across branches, tags, binaries, changelog, and release notes on one maintained proof lane.",
    "  - Focused verification `make check-release-candidate-release-identity` passed on the current commit, which closes this parent and leaves the next active child in document order as `choose the stable archive location for release evidence`.",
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
        "check-release-candidate-release-identity:",
        "\t@$(MAKE) check-release-candidate-branch-tag-identity",
        "\t@$(MAKE) check-release-candidate-changelog-version-notes-identity",
        "\t@$(MAKE) check-release-line-identity",
        "\t@python3 scripts/checks/release/check_release_candidate_release_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-release-identity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-release-identity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-release-identity line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-release-identity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
