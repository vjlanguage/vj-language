#!/usr/bin/env python3
"""
Lock the Stage 9 maintainer pre-tag evidence requirements child to one
canonical proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Maintainer Pre-Tag Evidence Requirements",
    "Use this block as the single release-governance owner for the Stage 9 product child `the Stage 9 queue names `make check-release-tag-approval` as the canonical owner for maintainer pre-tag evidence requirements`.",
    "The canonical closure proof for that child is `make check-release-pre-tag-evidence-requirements`.",
    "That aggregate lane must rerun `make check-release-tag-approval` so the same current candidate lane keeps one explicit answer to what maintainers must review before approving or continuing a Stage 9 tagging decision: one project-maintainer approver plus the exact same-candidate review bundle already required by `Canonical Tag Approval Authority` and `Canonical Tag Approval Review Evidence`.",
    "Treat `Canonical Tag Approval Authority` and `Canonical Tag Approval Review Evidence` as the downstream focused owners for that maintained proof lane. This aggregate child closes only the queue requirement that maintainers know the pre-tag evidence requirements; it does not replace the separate final-GA review handoff, candidate evidence archive, or final public tag-attachment lanes.",
    "Run `make check-release-pre-tag-evidence-requirements` after editing this section, either canonical tag-approval section, the approval-facing release checklist bullets, or contributor-facing wording about maintainer pre-tag evidence requirements so this child stays executable instead of falling back to umbrella prose.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-pre-tag-evidence-requirements` after editing Stage 9 release-governance docs, either canonical tag-approval owner section, the approval-facing release checklist bullets, or contributor-facing wording about maintainer pre-tag evidence requirements.",
    "- Treat `docs/project/RELEASE.md#canonical-maintainer-pre-tag-evidence-requirements` as the canonical owner for the Stage 9 product child `the Stage 9 queue names `make check-release-tag-approval` as the canonical owner for maintainer pre-tag evidence requirements`: keep `make check-release-tag-approval` green before that child is considered closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "    - [x] the Stage 9 queue names `make check-release-tag-approval` as the canonical owner for maintainer pre-tag evidence requirements",
    "      - `docs/project/RELEASE.md` now adds `Canonical Maintainer Pre-Tag Evidence Requirements`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-pre-tag-evidence-requirements`, and new focused checker `scripts/checks/release/check_release_pre_tag_evidence_requirements_policy.py` now keeps the Stage 9 child, the maintained `make check-release-tag-approval` lane, and the contributor/release-governance wording aligned on one executable proof path. Focused verification `make check-release-pre-tag-evidence-requirements` passed on the current commit, which closes this child and leaves the next active child in document order as `the Stage 9 queue keeps maintainer pre-tag evidence requirements synchronized with the candidate evidence archive and the final GA review handoff`.",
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
        "check-release-pre-tag-evidence-requirements:",
        "\t@$(MAKE) check-release-tag-approval",
        "\t@python3 scripts/checks/release/check_release_pre_tag_evidence_requirements_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile pre-tag-evidence-requirements line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release pre-tag-evidence-requirements line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing pre-tag-evidence-requirements line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 pre-tag-evidence-requirements line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
