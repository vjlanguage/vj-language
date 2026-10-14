#!/usr/bin/env python3
"""
Lock the Stage 9 tag-approval review evidence bundle to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Tag Approval Review Evidence",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate approver review bundle stays explicit on the same candidate identity` and for the minimum evidence a current release approver must review before approving a Stage 9 candidate `<release-identity>` tag.",
    "Before a project maintainer approves creating or pushing a candidate `<release-identity>` tag, they must review the same candidate identity across these minimum evidence lanes:",
    "- release identity consistency evidence: `make check-release-identity` and `make check-release-version-sync`",
    "- candidate changelog and migration-notes readiness evidence: `make check-release-prep-changelog-readiness` and `make check-release-prep-migration-notes-readiness`",
    "- candidate compatibility and artifact verification evidence: `make check-release-prep-compatibility-artifact-readiness` plus the recorded `make release-validate` run for that same candidate identity",
    "- candidate promotion and approval evidence: `make check-release-stage-evidence-bundle` plus the exact archived artifacts, notes, and validation logs being approved for that candidate",
    "The approver-facing checklist must name these exact evidence lanes for the same candidate identity instead of relying on private memory, chat summaries, or unrecorded local shell output.",
    "Treat `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for this review lane; this section fixes the minimum evidence the approver must review, not the deeper implementation details of each prerequisite.",
    "Run `make check-release-tag-approval-review-evidence` after editing this section, the approval-facing release checklist bullets, or contributor-facing tagging-review wording so the minimum Stage 9 approver evidence stays explicit.",
    "- [ ] The explicit current release approver has reviewed the minimum evidence bundle for the same candidate `<release-identity>`: `make check-release-identity`, `make check-release-version-sync`, `make check-release-prep-changelog-readiness`, `make check-release-prep-migration-notes-readiness`, `make check-release-prep-compatibility-artifact-readiness`, and `make check-release-stage-evidence-bundle`, plus the exact archived artifacts, notes, and validation logs being approved",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-tag-approval-review-evidence` after editing Stage 9 release-governance docs, the approval-facing release checklist bullets, or contributor-facing tagging-review wording.",
    "- Treat `docs/project/RELEASE.md#canonical-tag-approval-review-evidence` as the canonical owner for the Stage 9 GA launch-gate child `current candidate approver review bundle stays explicit on the same candidate identity` and for the minimum Stage 9 approver review bundle: before a project maintainer approves a candidate `<release-identity>` tag, they must review the same-candidate identity, changelog/migration readiness, compatibility plus recorded `make release-validate` evidence, and the exact archived artifacts/notes/logs being approved.",
)

REQUIRED_STAGE9_GA_LINES: tuple[str, ...] = (
    "- [x] Define who can approve a public tag and what evidence they must review",
    "  - [x] current candidate tag approval authority remains explicit and maintainer-owned",
    "  - [x] current candidate approver review bundle stays explicit on the same candidate identity",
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
    stage9_ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-tag-approval-review-evidence:",
        "\t@python3 scripts/checks/release/check_release_tag_approval_review_evidence.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile tag-approval-review-evidence line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release tag-approval-review-evidence line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing tag-approval-review-evidence line: {line}")

    for line in REQUIRED_STAGE9_GA_LINES:
        print(f"required_stage9_ga={line}")
        if line not in stage9_ga_text:
            failures.append(f"missing Stage 9 GA tag-approval-review-evidence line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
