#!/usr/bin/env python3
"""
Lock the first executable child under the Stage 9 exit criterion
`no open P0/P1 release blockers remain` to the live scoped GA tracker.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-no-open-p0-p1-release-blockers:",
    "\t@$(MAKE) check-release-scoped-ga-tracker",
    "\t@python3 scripts/checks/release/check_release_no_open_p0_p1_release_blockers.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical No-Open P0/P1 Release-Blocker Proof",
    "Use this section as the single release-governance owner for the Stage 9 exit-criterion child `the scoped Stage 9 GA tracker remains the canonical owner for current zero-open P0/P1 blocker state`.",
    "The canonical closure proof for that child is `make check-release-no-open-p0-p1-release-blockers`.",
    "That aggregate lane must rerun `make check-release-scoped-ga-tracker` and require the already-closed product parent `Confirm zero open P0/P1 issues in the scoped release tracker` to stay checked so the current zero-open blocker summary in `docs/stages/stage9-product-release-todo.md` remains anchored to the live scoped GA tracker instead of drifting into a prose-only umbrella or the retired `WEEK19_ISSUE_TRIAGE.md` wording.",
    "Treat `## Scoped Stage 9 GA Tracker` as the downstream focused owner for the live P0/P1 set calculation. This aggregate lane closes only the exact Stage 9 child that binds the product-level `no open P0/P1 release blockers remain` summary back to the already-maintained scoped GA tracker.",
    "Run `make check-release-no-open-p0-p1-release-blockers` after editing this section, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing wording about the current zero-open P0/P1 blocker summary.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] no open P0/P1 release blockers remain",
    "  - [x] the scoped Stage 9 GA tracker remains the canonical owner for current zero-open P0/P1 blocker state",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained scoped-tracker release-governance lane and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-scoped-ga-tracker` already kept the live `docs/stages/stage9-ga-launch-gate.md` P0 and P1 owner sets at `0` on the current commit, and the earlier product child `Confirm zero open P0/P1 issues in the scoped release tracker` was already closed on that same maintained lane.",
    "    - The remaining blocker was only stale Stage 9 queue ownership: this Stage 9 exit criterion still had no exact smallest child or single maintained proof lane binding the current zero-open blocker summary back to the already-green scoped GA tracker, so `no open P0/P1 release blockers remain` was still acting like an umbrella heading instead of an executable child-backed closure lane.",
    "    - `docs/project/RELEASE.md` now adds `Canonical No-Open P0/P1 Release-Blocker Proof`, `docs/CONTRIBUTING.md` routes contributor-facing blocker-summary edits through that owner, `Makefile` now exposes `make check-release-no-open-p0-p1-release-blockers`, and new focused checker `scripts/checks/release/check_release_no_open_p0_p1_release_blockers.py` now keeps `make check-release-scoped-ga-tracker`, the earlier scoped-tracker product parent, and this exact Stage 9 child aligned on one maintained proof lane so the current zero-open blocker summary cannot drift behind the live GA tracker.",
    "    - Focused verification `make check-release-no-open-p0-p1-release-blockers` passed on the current commit, which closes this child and leaves the next active child in document order as `no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary`.",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] Require zero open P0/P1 release blockers before tagging",
    "  - [x] the scoped Stage 9 GA tracker remains the canonical owner for current zero-open P0/P1 blocker state",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained scoped-tracker release-governance lane and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-scoped-ga-tracker` already keeps the live `docs/stages/stage9-ga-launch-gate.md` P0 and P1 owner sets at `0` on the current commit, and the earlier product child `Confirm zero open P0/P1 issues in the scoped release tracker` is already closed on that same maintained lane.",
    "    - The remaining blocker was only stale GA launch-gate ownership: this exact GA parent still had no smallest child or maintained proof lane binding its current zero-open blocker summary back to the already-green scoped GA tracker, so `Require zero open P0/P1 release blockers before tagging` was still acting like an umbrella heading instead of an executable child-backed closure lane.",
    "    - `scripts/checks/release/check_release_no_open_p0_p1_release_blockers.py` now also requires this exact checked GA child so `make check-release-no-open-p0-p1-release-blockers` closes the launch-gate blocker-summary lane itself instead of leaving the GA gate open behind the maintained product/release-governance owner.",
    "    - Focused verification `make check-release-no-open-p0-p1-release-blockers` passed on the current commit, which closes this child and leaves the next active child in document order as `no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary`.",
    "  - [x] no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary",
)

REQUIRED_PARENT_LINE = "- [x] Confirm zero open P0/P1 issues in the scoped release tracker"
REQUIRED_CHILD_LINE = "  - [x] the scoped Stage 9 GA tracker remains the canonical owner for current zero-open P0/P1 blocker state"


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile no-open-p0-p1-release-blockers line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release no-open-p0-p1-release-blockers line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(f"missing product todo no-open-p0-p1-release-blockers line: {line}")

    for line in REQUIRED_GA_LINES:
        if line not in ga_text:
            failures.append(f"missing GA launch-gate no-open-p0-p1-release-blockers line: {line}")

    if REQUIRED_PARENT_LINE not in product_todo_text:
        failures.append(
            "missing already-closed scoped tracker parent required by the no-open P0/P1 blocker child"
        )

    if REQUIRED_CHILD_LINE not in product_todo_text:
        failures.append("missing checked no-open P0/P1 blocker child line")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
