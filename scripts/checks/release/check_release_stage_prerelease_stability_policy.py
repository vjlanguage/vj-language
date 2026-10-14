#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 prerelease-stability proof lane.

This keeps the product-queue closure for prerelease breakage tolerance and
pre-GA stability surfaces bound to one executable owner instead of leaving the
parent checkbox open after its focused child lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage-prerelease-stability:",
    "\t@$(MAKE) check-release-stage-allowed-breakage",
    "\t@$(MAKE) check-release-stage-stable-surfaces",
    "\t@python3 scripts/checks/release/check_release_stage_prerelease_stability_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Prerelease Stability Boundary Proof",
    "Use this section as the single owner for the Stage 9 product child `Define what can still break within prerelease series and what must remain stable`.",
    "The canonical closure proof for that child is `make check-release-stage-prerelease-stability`.",
    "That aggregate lane must rerun `make check-release-stage-allowed-breakage` and",
    "`make check-release-stage-stable-surfaces` together so the current Stage 9 release-governance lane",
    "Run `make check-release-stage-prerelease-stability` after editing `docs/project/RELEASE.md`,",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-prerelease-stability` after editing Stage 9 release-governance docs, `docs/project/RELEASE.md`, the Stage 9 queue docs, or contributor-facing prerelease-stability wording.",
    "- Treat `docs/project/RELEASE.md#canonical-prerelease-stability-boundary-proof` as the canonical owner for the Stage 9 product child `Define what can still break within prerelease series and what must remain stable`: keep the allowed prerelease breakage lane and the pre-GA stability-surfaces lane green together before that product child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Define what can still break within prerelease series and what must remain stable",
    "  - [x] define allowed breakage within Alpha/Beta/RC",
    "  - [x] define which surfaces must already remain stable before GA",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again and ruled out because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: both focused child lanes were already green on maintained owner checks, yet this parent checkbox still remained unchecked with no aggregate closure command. `docs/project/RELEASE.md` now adds `Canonical Prerelease Stability Boundary Proof`, `docs/CONTRIBUTING.md` routes contributor-facing prerelease-stability wording through that owner, `Makefile` now exposes `make check-release-stage-prerelease-stability`, and new focused checker `scripts/checks/release/check_release_stage_prerelease_stability_policy.py` now keeps `make check-release-stage-allowed-breakage` and `make check-release-stage-stable-surfaces` aligned on one maintained closure lane. Focused verification `make check-release-stage-prerelease-stability` passed on the current commit, which closes this parent checkbox and leaves the next active child in document order as `identify the canonical version source or audited version-source set`.",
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
            failures.append(f"missing Makefile prerelease-stability line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release prerelease-stability line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing prerelease-stability line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo prerelease-stability line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
