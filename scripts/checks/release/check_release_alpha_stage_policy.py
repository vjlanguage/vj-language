#!/usr/bin/env python3
"""
Lock the Stage 9 GA launch-gate `Alpha` child to one aggregate proof lane.

This focused checker keeps the current Alpha / early Beta public-line decision
bound to the existing release-state and release-stage owners instead of leaving
the launch-gate child open after those focused lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Current Alpha-Stage Proof",
    "Use this section as the single owner for the Stage 9 GA launch-gate child `Alpha` under `Decide the real release train and naming`.",
    "The canonical closure proof for that child is `make check-release-alpha-stage`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-stage-entry-criteria`, and `make check-release-stage-exit-criteria` together so the current public line stays explicitly on the `Alpha / early Beta` prerelease track, the ordered `Alpha -> Beta -> RC -> GA` train stays fixed, and the release-stage policy for leaving `Alpha` remains explicit before later-stage promotion claims are allowed.",
    "Run `make check-release-alpha-stage` after editing `docs/project/RELEASE.md`, `README.md`, `docs/guides/FAQ.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `Alpha` child stays executable.",
    "Public docs may still point readers at the focused release-state, train-order, and stage-policy checks above, but this aggregate lane is the canonical closure proof for the launch-gate `Alpha` child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-alpha-stage` after editing `docs/project/RELEASE.md`, `README.md`, `docs/guides/FAQ.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording about the current public line.",
    "- Treat `docs/project/RELEASE.md#canonical-current-alpha-stage-proof` as the canonical owner for the Stage 9 GA launch-gate child `Alpha`: keep the current public release-state owner, the ordered release train owner, and the release-stage entry/exit policy green together before that launch-gate child is considered closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] Alpha",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity plus the shipped CLI identity already remained aligned on the current `v1.0.0-beta.1` prerelease line.",
    "  - The remaining blocker was governance-only rather than another compiler/runtime defect: the canonical current-state, train-order, and release-stage entry/exit owner lanes were already green in isolation, but this exact Stage 9 GA launch-gate child still had no aggregate closure proof tying them back to the current `Alpha / early Beta` public-line decision.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Current Alpha-Stage Proof`, `docs/CONTRIBUTING.md` routes contributor-facing Alpha-stage edits through that owner, `Makefile` now exposes `make check-release-alpha-stage`, and new focused checker `scripts/checks/release/check_release_alpha_stage_policy.py` now keeps `make check-release-current-state`, `make check-release-train-order`, `make check-release-stage-entry-criteria`, and `make check-release-stage-exit-criteria` aligned on one maintained closure lane. Focused verification `make check-release-alpha-stage` passed on the current commit, which closes this child checkbox and leaves the next active child in document order as `Beta`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-alpha-stage:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-train-order",
    "\t@$(MAKE) check-release-stage-entry-criteria",
    "\t@$(MAKE) check-release-stage-exit-criteria",
    "\t@python3 scripts/checks/release/check_release_alpha_stage_policy.py",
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
            failures.append(f"missing Makefile alpha-stage line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release alpha-stage owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING alpha-stage line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in gate_text:
            failures.append(f"missing GA launch-gate alpha-stage line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
