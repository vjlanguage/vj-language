#!/usr/bin/env python3
"""
Lock the Stage 9 queue docs to the same release-state and maturity boundary as
the public entrypoint docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-stage-queue-release-story-policy:",
    "\t@python3 scripts/checks/release/check_release_stage_queue_release_story_policy.py",
    "check-release-stage-queue-release-story:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-public-maturity-wording",
    "\t@$(MAKE) check-release-readme-faq-stage-entrypoints",
    "\t@python3 scripts/checks/release/check_release_stage_queue_release_story_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Stage Queue Release-State Proof",
    "Use this section as the single owner for the Stage 9 product child `stage queue docs that summarize current release status keep the same release-state and maturity boundary as those public entrypoints`.",
    "The canonical closure proof for that child is `make check-release-stage-queue-release-story`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-maturity-wording`, and `make check-release-readme-faq-stage-entrypoints` together so the Stage 9 queue docs keep the same current prerelease identity, the same Alpha / early Beta boundary, and the same canonical owner links as the README/FAQ/stage-overview public entrypoints.",
    "Run `make check-release-stage-queue-release-story` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or this section so the queue-doc release-state lane stays executable.",
    "Stage queue docs may still point readers at the focused public-entrypoint checks above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-queue-release-story` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the Stage 9 queue docs' current release-state and maturity boundary.",
    "- Treat `docs/project/RELEASE.md#canonical-stage-queue-release-state-proof` as the canonical owner for the Stage 9 product child `stage queue docs that summarize current release status keep the same release-state and maturity boundary as those public entrypoints`: the Stage 9 queue docs must keep the same current prerelease identity, the same Alpha / early Beta boundary, and the same canonical owner links as the README/FAQ/stage-overview public entrypoints before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "Current public release state: VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.",
    "Treat [../project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) and [../project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owners for current public release-state and maturity-boundary wording in this queue.",
    "- [x] FAQ, README, and stage docs no longer contradict each other",
    "  - [x] stage queue docs that summarize current release status keep the same release-state and maturity boundary as those public entrypoints",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity already remained `v1.0.0-beta.1` on the shipped CLI lane; the remaining blocker was not another compiler/runtime defect but that the Stage 9 queue docs themselves still lacked one focused owner lane tying their current-status wording back to the same public release-state and maturity-boundary owners already used by README, FAQ, and the stage overview.",
    "    - `docs/stages/stage9-product-release-todo.md` and `docs/stages/stage9-ga-launch-gate.md` now both state the current Stage 9 prerelease line directly and route that wording back to `docs/project/RELEASE.md#current-public-release-state` plus `#current-public-maturity-model`, `docs/project/RELEASE.md` now adds `Canonical Stage Queue Release-State Proof`, `docs/CONTRIBUTING.md` routes contributor-facing queue wording through that owner, `Makefile` now exposes `make check-release-stage-queue-release-story`, and new focused checker `scripts/checks/release/check_release_stage_queue_release_story_policy.py` now keeps the Stage 9 queue docs aligned with the same public release-state/maturity boundary already enforced for the public entrypoints. Focused verification `make check-release-stage-queue-release-story` passed on the current commit, which closes this child, closes the parent `FAQ, README, and stage docs no longer contradict each other`, and leaves the next active checkbox in document order as `changelog structure is credible for public release consumption`.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "Current public release state: VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.",
    "Until every launch-blocking item in this file is closed, the current public line remains Alpha / early Beta and must not be described as a finished GA/stable release.",
    "Treat [../project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) and [../project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owners for current public release-state and maturity-boundary wording in this gate.",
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
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stage-queue release-story line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stage-queue release-story line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing stage-queue release-story line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo stage-queue release-story line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing GA gate stage-queue release-story line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
