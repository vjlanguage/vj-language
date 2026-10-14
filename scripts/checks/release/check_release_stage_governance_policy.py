#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 release-stage governance proof lane.

This keeps the product-queue closure for Alpha/Beta/RC/GA entry/exit criteria
and promotion evidence bound to one executable owner instead of leaving the
parent checkbox open after its focused child lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage-governance:",
    "\t@$(MAKE) check-release-stage-entry-criteria",
    "\t@$(MAKE) check-release-stage-exit-criteria",
    "\t@$(MAKE) check-release-stage-evidence-bundle",
    "\t@python3 scripts/checks/release/check_release_stage_governance_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Stage Governance Proof",
    "Use this section as the single owner for the Stage 9 product child `Define entry/exit criteria for Alpha, Beta, RC, and GA in one release-governance doc`.",
    "The canonical closure proof for that child is `make check-release-stage-governance`.",
    "That aggregate lane must rerun `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, and `make check-release-stage-evidence-bundle` together so the current Stage 9 release-governance lane keeps the entry criteria, exit criteria, and minimum promotion evidence bundle for Alpha/Beta/RC/GA on one maintained owner.",
    "Run `make check-release-stage-governance` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, or the Stage 9 queue docs so the release-stage-governance lane stays executable instead of depending on three disconnected focused checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-governance` after editing Stage 9 release-governance docs, `docs/project/RELEASE.md`, or contributor-facing Alpha/Beta/RC/GA governance wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-stage-governance-proof` as the canonical owner for the Stage 9 product child `Define entry/exit criteria for Alpha, Beta, RC, and GA in one release-governance doc`: keep the Alpha/Beta/RC/GA entry criteria, exit criteria, and minimum promotion evidence bundle green together before that product child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Define entry/exit criteria for Alpha, Beta, RC, and GA in one release-governance doc",
    "  - [x] define entry criteria for Alpha, Beta, RC, and GA",
    "  - [x] define exit criteria for Alpha, Beta, RC, and GA",
    "  - [x] define which evidence bundle is mandatory before promotion between each stage",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the entry-criteria, exit-criteria, and promotion-evidence child lanes were already green on focused checks, yet the parent checkbox itself still remained unchecked with no aggregate closure command.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Release-Stage Governance Proof`, `docs/CONTRIBUTING.md` routes contributor-facing Alpha/Beta/RC/GA governance wording through that owner, `Makefile` now exposes `make check-release-stage-governance`, and new focused checker `scripts/checks/release/check_release_stage_governance_policy.py` now keeps `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, and `make check-release-stage-evidence-bundle` aligned on one maintained closure lane. Focused verification `make check-release-stage-governance` passed on the current commit, which closes this parent checkbox and leaves the next active child in document order as `define allowed breakage within Alpha/Beta/RC`.",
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
            failures.append(f"missing Makefile release-stage-governance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release release-stage-governance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-stage-governance line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo release-stage-governance line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
