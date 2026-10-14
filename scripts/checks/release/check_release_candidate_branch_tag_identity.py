#!/usr/bin/env python3
"""
Lock the Stage 9 product proof that candidate branch/tag naming stays on one
intended release identity.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Branch/Tag Identity Proof",
    "Use this section as the single release-governance owner for the Stage 9 product child `verify candidate tag/branch naming matches the intended release identity`.",
    "The canonical closure proof for that child is `make check-release-candidate-branch-tag-identity`.",
    "That aggregate lane must rerun `make check-release-beta-branch-policy`, `make check-release-rc-branch-policy`, `make check-release-ga-branch-tag-policy`, and `make check-release-candidate-branch-tag-procedure` together so every stage-owned candidate branch name and final tag lane keeps reusing the same intended `<release-identity>` contract instead of drifting into alternate prefixes, mismatched prerelease forms, or a detached final tag source.",
    "Treat `Canonical Beta Candidate Branch Procedure`, `Canonical RC Candidate Branch Procedure`, `Canonical GA Candidate Branch And Tag Procedure`, and `Canonical Candidate Branch And Tag Procedure End-To-End` as downstream focused owners for the stage-specific source and naming rules. This aggregate lane closes only the branch/tag identity child itself; it does not replace the separate changelog/version/notes identity lane.",
    "Run `make check-release-candidate-branch-tag-identity` after editing `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, Stage 9 release-governance wording about candidate branch/tag names, or contributor-facing claims about which branch/tag names are valid for the current release identity.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-branch-tag-identity` after editing Stage 9 release-governance docs, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing wording about candidate branch/tag names for the current release identity.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-branchtag-identity-proof` as the canonical owner for the Stage 9 product child `verify candidate tag/branch naming matches the intended release identity`: keep the Beta/RC/GA branch/tag naming rules and the end-to-end candidate branch/tag lane green together so every candidate branch/tag name still reuses the same intended `<release-identity>` contract.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] verify candidate tag/branch naming matches the intended release identity",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the canonical source-layer release identity was already aligned on `v1.0.0-beta.1`, while the existing Beta/RC/GA branch-tag policy lanes and the end-to-end candidate procedure lane were already green in isolation on the maintained release-governance surface.",
    "    - The remaining blocker was only stale product-queue ownership: this child still lacked one exact closure lane that forced the stage-specific candidate branch names plus the final candidate tag source to reuse the same intended `<release-identity>` contract on one proof path instead of relying on separate policy sections and loop memory.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Candidate Branch/Tag Identity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-branch-tag-identity`, and new focused checker `scripts/checks/release/check_release_candidate_branch_tag_identity.py` now keeps `make check-release-beta-branch-policy`, `make check-release-rc-branch-policy`, `make check-release-ga-branch-tag-policy`, and `make check-release-candidate-branch-tag-procedure` green together so candidate branch/tag naming stays on one intended release identity.",
    "    - Focused verification `make check-release-candidate-branch-tag-identity` passed on the current commit, which closes this child and leaves the next active child in document order as `verify changelog/version strings/release notes all match that same identity`.",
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
        "check-release-candidate-branch-tag-identity:",
        "\t@$(MAKE) check-release-beta-branch-policy",
        "\t@$(MAKE) check-release-rc-branch-policy",
        "\t@$(MAKE) check-release-ga-branch-tag-policy",
        "\t@$(MAKE) check-release-candidate-branch-tag-procedure",
        "\t@python3 scripts/checks/release/check_release_candidate_branch_tag_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-branch-tag-identity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-branch-tag-identity line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-branch-tag-identity line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-branch-tag-identity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
