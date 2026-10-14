#!/usr/bin/env python3
"""
Lock the Stage 9 release-readiness summary contract to five fixed dimensions.

This focused checker keeps docs/project/RELEASE.md as the single owner for the
summary shape instead of letting other status docs compete with different
dimension lists or ad-hoc headings.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-readiness-summary:",
    "\t@python3 scripts/checks/release/check_release_readiness_summary.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release-Readiness Summary Contract",
    "Use this section as the single owner for the Stage 9 product child `define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence`.",
    "Use this section as the single owner for the Stage 9 GA child `the release-readiness owner keeps the fixed five-dimension summary contract: current blockers, current maturity, supported surfaces, pending gates, latest evidence`.",
    "This canonical owner must always summarize the current Stage 9 release status through these five dimensions only:",
    "- `Current blockers`: the launch-blocking work that still prevents RC/GA truthfulness",
    "- `Current maturity`: the truthful public maturity/release state for the current line",
    "- `Supported surfaces`: the public product surfaces that are currently within the supported contract",
    "- `Pending gates`: the still-open checklists that must close before the public line can advance",
    "- `Latest evidence`: the most recent focused verification or archived evidence that proves the current status",
    "| Current blockers | [Current Public Release State](#current-public-release-state) plus the launch-blocking queue docs referenced there | Summarize only the active Stage 9 blockers that still prevent truthful RC/GA claims; route queue detail to `docs/stages/stage9-ga-launch-gate.md` and `docs/stages/stage9-product-release-todo.md` |",
    "| Current maturity | [Current Public Release State](#current-public-release-state), [Current Public Maturity Model](#current-public-maturity-model), and [Canonical Release-Maturity Terms](#canonical-release-maturity-terms) | Keep public maturity wording on the current Alpha / early Beta prerelease line until those owner sections change together with the real gate status |",
    "| Supported surfaces | [Release Artifact Layout](#release-artifact-layout), [CLI Version Identity](#cli-version-identity), [Release Identity Consistency](#release-identity-consistency), and the Express API tier contract owned by `docs/stages/stage9c-express-commercial-readiness.md` | Summarize only the currently supported release-line artifact, CLI, and framework surfaces; route detailed Express tier ownership back to the Stage 9C owner |",
    "| Pending gates | [Changelog Unreleased Boundary](#changelog-unreleased-boundary) plus the still-open release queues it points to | Route open gate detail to `docs/stages/stage9-ga-launch-gate.md`, `docs/stages/stage9-product-release-todo.md`, and `docs/stages/stage9c-express-commercial-readiness.md` instead of duplicating checklist truth here |",
    "| Latest evidence | [Current Release Notes Truth Surface](#current-release-notes-truth-surface) plus the latest archived/current proof docs it references | Name the latest focused verification or archived release evidence that supports the current status, and route deeper proof history to the owning Stage 9 queue or archive doc instead of writing a second evidence log here |",
    "Run `make check-release-readiness-summary` after editing this contract, the owner sections it cites, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, or `docs/CONTRIBUTING.md` so the five-dimension release-readiness summary boundary stays executable.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but `docs/project/RELEASE.md` still lacked one explicit owner contract that says which status dimensions a release-readiness summary must carry and where each dimension routes for detail. `docs/project/RELEASE.md` now adds `Release-Readiness Summary Contract`, fixes the five required dimensions (`Current blockers`, `Current maturity`, `Supported surfaces`, `Pending gates`, `Latest evidence`), and maps each one back to the exact owner lanes already maintained in the release doc or the Stage 9 queue docs. New focused checker `scripts/checks/release/check_release_readiness_summary.py` plus `Makefile` target `check-release-readiness-summary` now keep that five-dimension summary boundary executable instead of leaving it as prose. Focused verification remains `make check-release-readiness-summary`, and the next active child in document order is `mark overlapping older docs as archive/reference so they stop competing as truth sources`.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-readiness-summary` after editing `docs/project/RELEASE.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/CONTRIBUTING.md`, or contributor-facing wording about the fixed five-dimension Stage 9 release-readiness summary contract.",
    "- Treat `docs/project/RELEASE.md#release-readiness-summary-contract` as the canonical owner for the Stage 9 product child `define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence` and the Stage 9 GA child `the release-readiness owner keeps the fixed five-dimension summary contract: current blockers, current maturity, supported surfaces, pending gates, latest evidence`: keep the fixed five dimensions and the owner-section routing for blockers, maturity, supported surfaces, pending gates, and latest evidence aligned instead of letting queue docs or contributor guidance invent parallel summary shapes.",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "  - [x] the release-readiness owner keeps the fixed five-dimension summary contract: current blockers, current maturity, supported surfaces, pending gates, latest evidence",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the current source/build release identity already remained aligned on `v1.0.0-beta.1`, while the existing five-dimension summary contract in `docs/project/RELEASE.md` already kept `Current blockers`, `Current maturity`, `Supported surfaces`, `Pending gates`, and `Latest evidence` on one maintained owner lane.",
    "    - The remaining blocker was stale GA launch-gate ownership only: `docs/project/RELEASE.md#release-readiness-summary-contract` still named only the product queue child, and contributor guidance still lacked the same GA binding, so this exact GA child remained open even though `make check-release-readiness-summary` already proved the maintained five-dimension owner path.",
    "    - `docs/project/RELEASE.md` now treats `Release-Readiness Summary Contract` as the canonical owner for this exact GA child too, `docs/CONTRIBUTING.md` routes contributor-facing five-dimension summary edits through that shared owner, and `scripts/checks/release/check_release_readiness_summary.py` now requires the GA launch-gate child to stay closed against the same maintained summary-contract proof lane. Focused verification `make check-release-readiness-summary` passed on the current commit, which closes this child and leaves the next active child in document order as `overlapping release-adjacent docs stay reference/archive only instead of competing as current owners`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-readiness-summary line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release-readiness summary line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 release-readiness summary line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-readiness summary line: {line}")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA launch-gate release-readiness summary line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
