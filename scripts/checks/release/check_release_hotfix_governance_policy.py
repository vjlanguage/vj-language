#!/usr/bin/env python3
"""
Lock the Stage 9 post-GA hotfix evidence/tagging/communication lane to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Post-GA Hotfix Evidence, Tagging, And Communication",
    "Use this block as the single release-governance owner for the evidence, tagging, and communication rules that must accompany an already-allowed post-GA hotfix on the current Stage 9 line.",
    "Before a project maintainer publishes a post-GA hotfix `<next-patch-release-identity>`, the same hotfix identity must carry these exact closure lanes together:",
    "- hotfix evidence bundle: the triggering supported-surface defect write-up, the exact impacted GA surface, the focused regression commands that prove the fix, and the recorded `make release-validate` artifact verification run for that same rebuilt hotfix identity",
    "- hotfix tagging lane: one project maintainer approves the hotfix branch/tag, the branch uses `hotfix/<next-patch-release-identity>`, and the pushed tag plus release draft reuse that same `<next-patch-release-identity>` instead of inventing a second patch string",
    "- hotfix communication lane: `CHANGELOG.md` and `VERSION-NOTES.md` are updated for `<next-patch-release-identity>`, the user-impact summary plus upgrade/rollback guidance are written down, and the exact archived artifacts, checksums, and validation notes referenced by the public hotfix announcement stay attached to that same identity",
    "Public hotfix docs, release checklists, and release drafts must name these exact lanes for the same hotfix identity instead of relying on ad-hoc maintainer memory or post-publish cleanup.",
    "Treat `Canonical Post-GA Hotfix Allowance`, `Canonical Tag Approval Authority`, `Canonical Tag Approval Review Evidence`, `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, and `Canonical Release-Stage Promotion Evidence Bundle` as prerequisite owners for this lane; this section fixes what must accompany an allowed hotfix, not the separate decision of whether the hotfix is allowed at all.",
    "Run `make check-release-hotfix-governance` after editing this section, the `Hotfix Process` checklist bullets, or contributor-facing hotfix evidence/tagging/communication wording so the Stage 9 post-GA hotfix closure lane stays explicit.",
    "- [ ] Confirm `docs/project/RELEASE.md#canonical-post-ga-hotfix-allowance` is satisfied and record the triggering supported-surface defect, impact scope, and why the normal release train is too late",
    "- [ ] Run the focused regression commands for the defect, run `make release-validate` for the rebuilt `<next-patch-release-identity>` artifact, and archive the exact validation notes that will be attached to the hotfix release",
    "- [ ] Update `CHANGELOG.md` and `VERSION-NOTES.md` for `<next-patch-release-identity>` with the supported-surface impact summary plus upgrade/rollback guidance",
    "- [ ] A project maintainer approves the hotfix branch/tag before publication, the branch remains `hotfix/<next-patch-release-identity>`, and the public tag/release draft reuse that same `<next-patch-release-identity>`",
    "- [ ] Publish the hotfix announcement/release draft with the same archived artifacts, checksums, validation notes, and user-facing impact guidance referenced above",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-hotfix-governance` after editing Stage 9 release-governance docs, the `Hotfix Process` checklist bullets, or contributor-facing hotfix evidence/tagging/communication wording.",
    "- Treat `docs/project/RELEASE.md#canonical-post-ga-hotfix-evidence-tagging-and-communication` as the canonical owner for the Stage 9 post-GA hotfix closure lane: an allowed hotfix must carry one maintainer-approved hotfix identity, the focused fix evidence plus `make release-validate`, and the exact changelog/version-notes/announcement guidance for that same identity.",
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

    required_make_lines = (
        "check-release-hotfix-governance:",
        "\t@$(MAKE) check-release-hotfix-allowance",
        "\t@python3 scripts/checks/release/check_release_hotfix_governance_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile hotfix-governance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release hotfix-governance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing hotfix-governance line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
