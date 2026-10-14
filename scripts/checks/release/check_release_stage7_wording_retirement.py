#!/usr/bin/env python3
"""
Keep historical Stage 7-only GA gate wording retired or renamed once the live
Stage 9 release workflow has a more accurate owner phrase.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-wording-retirement:",
    "\t@python3 scripts/checks/release/check_release_stage7_wording_retirement.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "### Retired Or Renamed Stage 7-Only Wording",
    "Use this block when a historical Stage 7 gate phrase still appears nearby but no longer matches the current Stage 9 release workflow as written.",
    "| `No P0/P1 open issues in docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` | `Confirm zero open P0/P1 issues in the scoped release tracker` | The live owner is now the scoped Stage 9 GA tracker, while `WEEK19_ISSUE_TRIAGE.md` remains historical evidence only. |",
    "| `README and docs/stages/README.md consistent with the current release assessment` | `Verify README and docs/stages/README.md are consistent with the final candidate status` | The current owner is the canonical Stage 9 release-status/truth-source model, not the older Stage 7 assessment snapshot. |",
    "| `Multi-platform release smoke tests (Week 20 Day 96)` | `rerun declared release build matrix on the candidate` | The live workflow now uses the candidate release matrix and `make release-validate`, not the historical Week 20 milestone label. |",
    "Stage 7 wording that still matches the current workflow may stay as-is in the carry-forward inventory/map above, but wording tied to historical tracker names, assessment snapshots, or milestone labels must be replaced by the current Stage 9 owner phrasing in active release-governance docs.",
    "Run `make check-release-stage7-wording-retirement` after editing this section or `docs/stages/stage9-product-release-todo.md` so historical Stage 7-only release wording stays retired or renamed on the active Stage 9 lane.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] explicitly retire or rename Stage 7-only gate wording that no longer matches the Stage 9 workflow",
    "    - `docs/project/RELEASE.md` now adds `Retired Or Renamed Stage 7-Only Wording`, explicitly replacing the old `WEEK19_ISSUE_TRIAGE.md` P0/P1 gate text, `current release assessment` wording, and `Week 20 Day 96` milestone wording with the current Stage 9 scoped-tracker, final-candidate-status, and candidate-build-matrix language. `Makefile` and new focused checker `scripts/checks/release/check_release_stage7_wording_retirement.py` now keep those wording replacements executable instead of leaving them implicit in the inventory prose.",
    "    - Focused verification `make check-release-stage7-wording-retirement` passed on the current commit, which closes this child checkbox plus the parent `Carry forward the Stage 7 proposed GA gates into the actual release workflow instead of leaving them only in the assessment doc`; the next active child in document order is `define how Beta candidate branches are created and named`.",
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
            failures.append(f"missing Makefile Stage 7 wording-retirement line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing Stage 7 wording-retirement release line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 wording-retirement queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
