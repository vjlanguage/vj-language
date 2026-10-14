#!/usr/bin/env python3
"""
Lock the Stage 9 GA launch-gate `GA` child to one aggregate proof lane.

This focused checker keeps the current Alpha / early Beta public-line story
bound to the existing version-series, promotion-evidence, and final-GA
branch/tag owners instead of leaving the launch-gate child open after those
focused lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Current GA-Stage Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `GA` under `Decide the real release train and naming`.",
    "The canonical closure proof for that child is `make check-release-ga-stage`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-ga-branch-tag-policy` together so the current public line keeps one explicit `Alpha / early Beta` story, the ordered `Alpha -> Beta -> RC -> GA` train and active `1.x` series stay fixed, the minimum `RC -> GA` promotion evidence remains explicit, and the final GA candidate branch/tag lane stays named before any stable public GA claim is allowed.",
    "Run `make check-release-ga-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `GA` child stays executable.",
    "Public docs may still point readers at the focused release-state, train-order, version-series, promotion-evidence, and GA-branch/tag checks above, but this aggregate lane is the canonical closure proof for the launch-gate `GA` child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording about the current public line.",
    "- Treat `docs/project/RELEASE.md#canonical-current-ga-stage-proof` as the canonical owner for the Stage 9 GA launch-gate child `GA`: keep the current public release-state owner, the ordered release train owner, the active version-series owner, the release-stage entry/exit policy, the promotion-evidence bundle owner, and the final GA candidate branch/tag owner green together before that launch-gate child is considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] Decide the real release train and naming:",
    "  - [x] GA",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity plus the shipped CLI identity already remained aligned on the current `v1.0.0-beta.1` prerelease line, and the remaining blocker was governance-only rather than another compiler/runtime defect.",
    "    - The focused GA-stage owners were already green in isolation, but this exact Stage 9 GA launch-gate child still had no aggregate closure proof tying the current `Alpha / early Beta` public-line story to the explicit `1.x` version-series owner, the minimum `RC -> GA` promotion-evidence bundle, and the final GA candidate branch/tag procedure before any stable public GA claim is allowed.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Current GA-Stage Proof`, `docs/CONTRIBUTING.md` routes contributor-facing GA-stage edits through that owner, `Makefile` now exposes `make check-release-ga-stage`, and new focused checker `scripts/checks/release/check_release_ga_stage_policy.py` now keeps `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-ga-branch-tag-policy` aligned on one maintained closure lane. Focused verification `make check-release-ga-stage` passed on the current commit, which closes this child checkbox and the parent `Decide the real release train and naming`; the next active child in document order is `Decide the actual version series and make docs/build outputs consistent`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-ga-stage:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-train-order",
    "\t@$(MAKE) check-release-active-version-series",
    "\t@$(MAKE) check-release-stage-entry-criteria",
    "\t@$(MAKE) check-release-stage-exit-criteria",
    "\t@$(MAKE) check-release-stage-evidence-bundle",
    "\t@$(MAKE) check-release-ga-branch-tag-policy",
    "\t@python3 scripts/checks/release/check_release_ga_stage_policy.py",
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
    gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile ga-stage line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release ga-stage owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING ga-stage line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in gate_text:
            failures.append(f"missing GA launch-gate ga-stage line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
