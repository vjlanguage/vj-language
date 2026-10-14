#!/usr/bin/env python3
"""
Lock the Stage 9 pre-tag command sequence to one canonical runnable owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Pre-Tag Command Sequence",
    "Use this block as the single release-governance owner for the exact command sequence maintainers must be able to run from the docs before creating or pushing a Stage 9 candidate tag.",
    "Before `Release Procedure -> Step 6: Create Tag` is treated as ready, the current candidate lane must already expose one doc-owned pre-tag command sequence that a maintainer can run in order without reconstructing hidden prerequisites from chat, loop notes, or tribal memory.",
    "Run the current pre-tag command sequence in this exact order:",
    "make check-release-version-consistency",
    "make check-release-prep-changelog-readiness",
    "make check-release-prep-migration-notes-readiness",
    "make check-release-candidate-test-build-gates",
    "zig build test",
    "zig build test-w15-backend",
    "zig build test -Dasan=true -Dubsan=true",
    "make check-release-vjpm-candidate-smoke",
    "make check-release-candidate-build-matrix",
    "zig build candidate-release-matrix",
    "make check-release-prep-compatibility-artifact-readiness",
    "make release-validate",
    "make check-release-tag-approval",
    "Treat `Canonical Version Consistency Checks`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, `Canonical Release Validation Entry Point`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this sequence. This section owns the runnable pre-tag command order itself, not the deeper closure rules of those child gates.",
    "Treat `Release Procedure -> Step 3: Update Changelog`, `Release Procedure -> Step 5: Test Release Build`, and `Release Procedure -> Step 6: Create Tag` as downstream consumers of this owner so the procedure examples keep one exact pre-tag command lane instead of scattering the order across multiple prose blocks.",
    "Run `make check-release-pre-tag-commands` after editing this section, the release-procedure pre-tag command block, or contributor-facing wording about which commands must be run before a Stage 9 candidate tag is created or pushed.",
    "Before release artifacts, install/smoke validation, approval review, or tag creation continue, rerun the canonical pre-tag command sequence instead of reconstructing the order from multiple owner sections:",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-pre-tag-commands` after editing the Stage 9 release-governance pre-tag owner, the release-procedure pre-tag command block, or contributor-facing wording about which commands must run before a candidate tag is created or pushed.",
    "- Treat `docs/project/RELEASE.md#canonical-pre-tag-command-sequence` as the canonical owner for the current Stage 9 pre-tag command lane: maintainers must be able to run `make check-release-version-consistency`, `make check-release-prep-changelog-readiness`, `make check-release-prep-migration-notes-readiness`, `make check-release-candidate-test-build-gates`, `zig build test`, `zig build test-w15-backend`, `zig build test -Dasan=true -Dubsan=true`, `make check-release-vjpm-candidate-smoke`, `make check-release-candidate-build-matrix`, `zig build candidate-release-matrix`, `make check-release-prep-compatibility-artifact-readiness`, `make release-validate`, and `make check-release-tag-approval` in the documented order without reconstructing hidden prerequisites from chat or tribal memory.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-pre-tag-commands:",
    "\t@$(MAKE) check-release-version-consistency",
    "\t@$(MAKE) check-release-prep-changelog-readiness",
    "\t@$(MAKE) check-release-prep-migration-notes-readiness",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@$(MAKE) check-release-vjpm-candidate-smoke",
    "\t@$(MAKE) check-release-candidate-build-matrix",
    "\t@$(MAKE) check-release-prep-compatibility-artifact-readiness",
    "\t@$(MAKE) check-release-tag-approval",
    "\t@python3 scripts/checks/release/check_release_pre_tag_commands.py",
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
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile pre-tag command line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release pre-tag command line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing pre-tag command line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
