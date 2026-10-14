#!/usr/bin/env python3
"""
Lock the Stage 7 GA-gate carry-forward parent to one aggregate Stage 9 proof
lane instead of leaving closure implied by three separate child notes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-gate-carry-forward:",
    "\t@$(MAKE) check-release-stage7-gate-inventory",
    "\t@$(MAKE) check-release-stage7-gate-mapping",
    "\t@$(MAKE) check-release-stage7-wording-retirement",
    "\t@python3 scripts/checks/release/check_release_stage7_gate_carry_forward.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Stage 7 Gate Carry-Forward Proof",
    "Use this block as the single release-governance owner for the Stage 9 product parent `Carry forward the Stage 7 proposed GA gates into the actual release workflow instead of leaving them only in the assessment doc`.",
    "The canonical closure proof for that parent is `make check-release-stage7-gate-carry-forward`.",
    "That aggregate lane must rerun `make check-release-stage7-gate-inventory`, `make check-release-stage7-gate-mapping`, and `make check-release-stage7-wording-retirement` together so the current carry-forward inventory, the still-active owner/check map, and the retired Stage 7 wording replacements stay green on the same Stage 9 release lane instead of drifting as three unrelated historical notes.",
    "Treat `Stage 7 Proposed GA Gate Inventory`, `Still-Active Stage 7 Gate To Stage 9 Owner/Check Map`, and `Retired Or Renamed Stage 7-Only Wording` as the focused downstream owners for the three child lanes. This aggregate lane closes only the exact Stage 9 product parent about carrying forward the still-relevant Stage 7 GA gates into the live Stage 9 workflow.",
    "Run `make check-release-stage7-gate-carry-forward` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage7-production-readiness-assessment.md`, or `docs/stages/stage9-product-release-todo.md` for this Stage 7 carry-forward lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage7-gate-carry-forward` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage7-production-readiness-assessment.md`, or `docs/stages/stage9-product-release-todo.md` for this Stage 7 carry-forward lane.",
    "- Treat `docs/project/RELEASE.md#canonical-stage-7-gate-carry-forward-proof` as the canonical owner for the Stage 9 product parent `Carry forward the Stage 7 proposed GA gates into the actual release workflow instead of leaving them only in the assessment doc`: keep the inventory lane, the still-active owner/check map, and the retired-wording lane green together before that parent is considered closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Carry forward the Stage 7 proposed GA gates into the actual release workflow instead of leaving them only in the assessment doc",
    "  - [x] inventory Stage 7 proposed GA gates that still matter",
    "  - [x] map still-active Stage 7 gates to canonical Stage 9 owner sections and checks",
    "  - [x] explicitly retire or rename Stage 7-only gate wording that no longer matches the Stage 9 workflow",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again and ruled out because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the current carry-forward inventory, the still-active owner/check map, and the retired Stage 7 wording replacements were already green on maintained release-governance lanes, yet this parent checkbox still remained open with no aggregate closure command tying those three child owners together.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Stage 7 Gate Carry-Forward Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-stage7-gate-carry-forward`, and new focused checker `scripts/checks/release/check_release_stage7_gate_carry_forward.py` now keeps `make check-release-stage7-gate-inventory`, `make check-release-stage7-gate-mapping`, and `make check-release-stage7-wording-retirement` green together so this parent cannot drift behind the already-closed child lanes.",
    "  - Focused verification `make check-release-stage7-gate-carry-forward` passed on the current commit, which closes this parent and leaves the next active item in document order as `release stages and compatibility guarantees are explicit`.",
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

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 carry-forward line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release Stage 7 carry-forward line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing Stage 7 carry-forward line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 Stage 7 carry-forward line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
