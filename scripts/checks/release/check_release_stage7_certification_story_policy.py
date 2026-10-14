#!/usr/bin/env python3
"""
Lock the aggregate Stage 7 certification-boundary proof lane to one canonical
owner so the Stage 9 product queue can close on a single maintained command.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-certification-story:",
    "\t@$(MAKE) check-release-stage7-certification-boundary",
    "\t@$(MAKE) check-release-stage7-truth-source-link",
    "\t@python3 scripts/checks/release/check_release_stage7_certification_story_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Stage 7 Certification Boundary Proof",
    "Use this section as the single owner for the Stage 9 product child `Explicitly document that Stage 7 component completion reflects implementation breadth, not public release certification`.",
    "The canonical closure proof for that child is `make check-release-stage7-certification-story`.",
    "That aggregate lane must rerun `make check-release-stage7-certification-boundary` and `make check-release-stage7-truth-source-link` together so the Stage 7 roadmap surfaces keep both the non-certification wording and the canonical Stage 9 release-owner link on one maintained maturity boundary.",
    "Run `make check-release-stage7-certification-story` after editing `docs/stages/README.md`, `docs/stages/stage7-todo.md`, `docs/stages/stage7-production-readiness-assessment.md`, `docs/project/RELEASE.md`, or the Stage 9 queue docs so the Stage 7 certification-boundary lane stays executable instead of depending on two disconnected focused checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage7-certification-story` after editing `docs/stages/README.md`, `docs/stages/stage7-todo.md`, `docs/stages/stage7-production-readiness-assessment.md`, `docs/project/RELEASE.md`, or contributor-facing wording about Stage 7 completion versus public release certification.",
    "- Treat `docs/project/RELEASE.md#canonical-stage-7-certification-boundary-proof` as the canonical owner for the Stage 9 product Stage 7 certification lane: the Stage 7 roadmap docs must keep both the non-GA-certification wording and the Stage 9 maturity-owner link green together before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Explicitly document that Stage 7 component completion reflects implementation breadth, not public release certification",
    "  - [x] add explicit wording to Stage docs that Stage 7 completion is not GA certification",
    "  - [x] link that wording back to the current release-readiness truth source",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: both Stage 7 maturity-boundary children were already closed on focused lanes, yet the parent checkbox itself still remained unchecked with no aggregate closure command.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Stage 7 Certification Boundary Proof`, `docs/CONTRIBUTING.md` routes contributor-facing Stage 7 maturity wording through that owner, `Makefile` now exposes `make check-release-stage7-certification-story`, and new focused checker `scripts/checks/release/check_release_stage7_certification_story_policy.py` now keeps `make check-release-stage7-certification-boundary` and `make check-release-stage7-truth-source-link` aligned on one maintained closure lane. Focused verification `make check-release-stage7-certification-story` passed on the current commit, which closes this parent checkbox and leaves the next active checkbox in document order as `public docs agree on current version maturity`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 certification-story line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release Stage 7 certification-story line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing Stage 7 certification-story line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo Stage 7 certification-story line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
