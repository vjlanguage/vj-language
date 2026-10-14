#!/usr/bin/env python3
"""
Keep the Stage 7 proposed GA-gate carry-forward inventory anchored to one
current Stage 9 owner instead of letting the historical assessment become a
parallel live checklist.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-gate-inventory:",
    "\t@python3 scripts/checks/release/check_release_stage7_gate_inventory.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 7 Proposed GA Gate Inventory",
    "Use this block as the single current carry-forward inventory owner for the Stage 7 proposed GA exit gates that still matter on the Stage 9 release line.",
    "The Stage 7 assessment remains historical context, not a second live release checklist: every proposed Stage 7 GA gate must either point at a current Stage 9 owner section/check lane or be explicitly retired/replaced when the old wording no longer matches the real release workflow.",
    "| `zig build test` + `test-w15-backend` green without subprocess retry | Still active | `docs/stages/stage9-ga-launch-gate.md` launch-blocking stability workstream and its focused no-retry proof lanes |",
    "| No P0/P1 open issues in `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` | Retired as written; replaced by a Stage 9 scoped tracker gate | `docs/stages/stage9-product-release-todo.md` candidate-release gate `Confirm zero open P0/P1 issues in the scoped release tracker`; `WEEK19_ISSUE_TRIAGE.md` remains historical evidence, not the live owner |",
    "Run `make check-release-stage7-gate-inventory` after editing this section, `docs/stages/stage7-production-readiness-assessment.md`, or `docs/stages/stage9-product-release-todo.md` so the Stage 7 proposed GA gates keep one current Stage 9 carry-forward inventory.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] inventory Stage 7 proposed GA gates that still matter",
    "    - `docs/project/RELEASE.md` now adds `Stage 7 Proposed GA Gate Inventory`, classifying each proposed Stage 7 GA gate as either still active on the current Stage 9 line or explicitly replaced by a newer Stage 9 workflow owner. The inventory keeps the no-retry test gate, ASAN/UBSAN cleanliness, Express workaround removal, canonical `main.cpp` driver ownership, public-doc consistency, and multi-platform release smoke validation on explicit Stage 9 owners, while retiring the old `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` P0/P1 wording in favor of the scoped release tracker now used by Stage 9. `Makefile` and new focused checker `scripts/checks/release/check_release_stage7_gate_inventory.py` now keep that carry-forward inventory executable.",
    "  - [x] map still-active Stage 7 gates to canonical Stage 9 owner sections and checks",
    "  - [x] explicitly retire or rename Stage 7-only gate wording that no longer matches the Stage 9 workflow",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 gate inventory line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing Stage 7 gate inventory release line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 gate inventory queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
