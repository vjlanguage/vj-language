#!/usr/bin/env python3
"""
Lock the Stage 9 tag-approval authority to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Tag Approval Authority",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate tag approval authority remains explicit and maintainer-owned` and for who may approve creating or pushing a Stage 9 release tag.",
    "At Stage 9, only a project maintainer may approve a candidate `<release-identity>` tag or authorize automation to create/push that tag.",
    "Contributors, CI jobs, release-draft editors, or artifact builders may prepare the candidate, but they do not count as tag approvers unless they are also acting as a project maintainer for that release decision.",
    "Each candidate tag must have one explicit current release approver before tagging starts; if that approver changes, update this section, contributor guidance, and the approval-facing checklist in the same change instead of relying on ad-hoc chat, private memory, or post-push cleanup.",
    "Treat `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for the same approval lane; this section fixes who may approve tags, not the full evidence bundle they must review.",
    "Run `make check-release-tag-approval-authority` after editing this section, the release-prep checklist bullets, or contributor-facing tagging-approval wording so Stage 9 tag authority stays explicit.",
    "- [ ] The candidate `<release-identity>` tag is approved by one explicit current release approver who is a project maintainer",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-tag-approval-authority` after editing Stage 9 release-governance docs, the release-prep checklist bullets, or contributor-facing tagging-approval wording.",
    "- Treat `docs/project/RELEASE.md#canonical-tag-approval-authority` as the canonical owner for the current Stage 9 tag-approval authority and the Stage 9 GA launch-gate child `current candidate tag approval authority remains explicit and maintainer-owned`: only a project maintainer may approve creating or pushing a candidate `<release-identity>` tag, and the approval-facing checklist must keep that authority explicit instead of delegating it to CI, contributors without maintainer rights, or post-push cleanup.",
)

REQUIRED_STAGE9_GA_LINES: tuple[str, ...] = (
    "- [x] Define who can approve a public tag and what evidence they must review",
    "  - [x] current candidate tag approval authority remains explicit and maintainer-owned",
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
    stage9_ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-tag-approval-authority:",
        "\t@python3 scripts/checks/release/check_release_tag_approval_authority.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile tag-approval-authority line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release tag-approval-authority line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing tag-approval-authority line: {line}")

    for line in REQUIRED_STAGE9_GA_LINES:
        print(f"required_stage9_ga={line}")
        if line not in stage9_ga_text:
            failures.append(f"missing Stage 9 GA tag-approval-authority line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
