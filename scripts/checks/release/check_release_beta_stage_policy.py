#!/usr/bin/env python3
"""
Lock the Stage 9 GA launch-gate `Beta` child to one aggregate proof lane.

This focused checker keeps the current Alpha / early Beta public-line story
bound to the existing version-series, promotion-evidence, and Beta-candidate
owners instead of leaving the launch-gate child open after those focused lanes
already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Current Beta-Stage Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `Beta` under `Decide the real release train and naming`.",
    "The canonical closure proof for that child is `make check-release-beta-stage`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-beta-branch-policy` together so the current public line keeps one explicit `Alpha / early Beta` story, the ordered `Alpha -> Beta -> RC -> GA` train and active `1.x` series stay fixed, the minimum `Alpha -> Beta` and `Beta -> RC` promotion evidence remains explicit, and the first Beta candidate branch lane stays named before later promotion claims are allowed.",
    "Run `make check-release-beta-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `Beta` child stays executable.",
    "Public docs may still point readers at the focused release-state, train-order, version-series, promotion-evidence, and Beta-branch checks above, but this aggregate lane is the canonical closure proof for the launch-gate `Beta` child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-beta-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording about the current public line.",
    "- Treat `docs/project/RELEASE.md#canonical-current-beta-stage-proof` as the canonical owner for the Stage 9 GA launch-gate child `Beta`: keep the current public release-state owner, the ordered release train owner, the active version-series owner, the release-stage entry/exit policy, the promotion-evidence bundle owner, and the Beta candidate branch owner green together before that launch-gate child is considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] Beta",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity plus the shipped CLI identity already remained aligned on the current `v1.0.0-beta.1` prerelease line, and the remaining blocker was governance-only rather than another compiler/runtime defect.",
    "  - The focused Beta-stage owners were already green in isolation, but this exact Stage 9 GA launch-gate child still had no aggregate closure proof tying the current `Alpha / early Beta` public-line story to the explicit `1.x` version-series owner, the minimum promotion-evidence bundle, and the Beta candidate branch procedure before later promotion claims.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Current Beta-Stage Proof`, `docs/CONTRIBUTING.md` routes contributor-facing Beta-stage edits through that owner, `Makefile` now exposes `make check-release-beta-stage`, and new focused checker `scripts/checks/release/check_release_beta_stage_policy.py` now keeps `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-beta-branch-policy` aligned on one maintained closure lane. Focused verification `make check-release-beta-stage` passed on the current commit, which closes this child checkbox and leaves the next active child in document order as `RC`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-beta-stage:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-train-order",
    "\t@$(MAKE) check-release-active-version-series",
    "\t@$(MAKE) check-release-stage-entry-criteria",
    "\t@$(MAKE) check-release-stage-exit-criteria",
    "\t@$(MAKE) check-release-stage-evidence-bundle",
    "\t@$(MAKE) check-release-beta-branch-policy",
    "\t@python3 scripts/checks/release/check_release_beta_stage_policy.py",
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
            failures.append(f"missing Makefile beta-stage line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release beta-stage owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING beta-stage line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in gate_text:
            failures.append(f"missing GA launch-gate beta-stage line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
