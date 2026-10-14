#!/usr/bin/env python3
"""
Lock the Stage 9 candidate branch/tag procedure end to end to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Branch And Tag Procedure End-To-End",
    "Use this block as the single release-governance owner for how a Stage 9 candidate moves from branch selection through the final tag lane without switching to an unowned source branch or detached commit mid-procedure.",
    "- Beta candidate: create `release/<release-identity>` from `develop` as defined by `Canonical Beta Candidate Branch Procedure`, keep the remaining candidate-prep steps on that same branch, and create the prerelease tag/release draft only from that same candidate lane.",
    "- RC candidate: create `release/<release-identity>` from the current validated Beta candidate branch as defined by `Canonical RC Candidate Branch Procedure`, rerun the remaining candidate-prep steps on that same RC branch, and create the RC prerelease tag/release draft only from that same lane.",
    "- GA candidate: keep the current validated RC candidate branch as the only final candidate source lane as defined by `Canonical GA Candidate Branch And Tag Procedure`, rerun the final candidate-prep and approval steps on that same RC branch tip, and create the final stable `<release-identity>` tag only from that exact validated tip.",
    "Treat `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, `Canonical Beta Candidate Branch Procedure`, `Canonical RC Candidate Branch Procedure`, and `Canonical GA Candidate Branch And Tag Procedure` as downstream consumers of this owner: the stage-specific branch source rule and the final tag source rule must stay aligned as one end-to-end candidate lane.",
    "Run `make check-release-candidate-branch-tag-procedure` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing Stage 9 candidate branch/tag wording so the end-to-end lane stays explicit.",
    "Use the canonical candidate-lane owner that matches the current promotion stage before running the example commands below, and keep the same owner lane through the final tag step:",
    "Before tagging, confirm the tag source matches the same candidate lane that owned Step 1:",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-branch-tag-procedure` after editing Stage 9 release-governance docs, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing candidate branch/tag wording.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-branch-and-tag-procedure-end-to-end` as the canonical owner for the Stage 9 end-to-end candidate lane: Beta starts from `develop`, RC starts from the current validated Beta candidate branch, GA stays on the current validated RC candidate branch, and the final tag must come from that same stage-owned lane instead of switching branches or detached commits mid-procedure.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] candidate branch / tag procedure is documented end to end",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was no longer another compiler/runtime defect but the release-governance lane still lacked one executable owner that tied `Release Procedure -> Step 1: Create Release Branch` and `Release Procedure -> Step 6: Create Tag` back to the same stage-specific candidate source lane from Beta through GA. `docs/project/RELEASE.md` now adds `Canonical Candidate Branch And Tag Procedure End-To-End`, explicitly requiring Beta to stay on its `develop`-cut candidate branch, RC to stay on its validated Beta-derived candidate branch, and GA to keep the validated RC branch tip as the only final tag source instead of switching to a detached commit or second branch mid-procedure. `docs/CONTRIBUTING.md`, `Makefile`, and focused checker `scripts/checks/release/check_release_candidate_branch_tag_procedure.py` now keep that end-to-end branch/tag lane executable instead of leaving Step 1 and Step 6 coupled only by prose memory.",
    "    - Focused verification `make check-release-candidate-branch-tag-procedure` passed on the current commit, which closes this child checkbox; the next active child in document order is `required evidence bundle contents are defined and versioned`.",
)

REQUIRED_GATE_PARENT_LINES: tuple[str, ...] = (
    "- [x] Define Beta, RC, and GA candidate branch/tag procedure",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance candidate branch/tag lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the focused Beta, RC, and GA branch/tag children were already green, and the end-to-end owner `Canonical Candidate Branch And Tag Procedure End-To-End` was already green on the same candidate lane, but this exact GA launch-gate parent still remained open with no executable closure note tying it to that maintained proof path. `docs/stages/stage9-ga-launch-gate.md` now splits this umbrella into exact child checkboxes, and `scripts/checks/release/check_release_candidate_branch_tag_procedure.py` now also requires this exact checked GA launch-gate parent so `make check-release-candidate-branch-tag-procedure` closes the candidate branch/tag procedure itself instead of leaving the later GA gate checklist behind the maintained proof lane. Focused verification `make check-release-candidate-branch-tag-procedure` passed on the current commit, which closes this parent and leaves the next active item in document order as `Define the exact command checklist for a candidate commit`.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Create a candidate release branch procedure for Beta, RC, and GA",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance candidate branch/tag lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the focused Beta, RC, and GA branch/tag children were already green, and the end-to-end owner `Canonical Candidate Branch And Tag Procedure End-To-End` was already green on the same candidate lane, but this exact Stage 9 product parent still remained open with no executable closure note tying it to that maintained proof path. `scripts/checks/release/check_release_candidate_branch_tag_procedure.py` now also requires this exact checked product parent so `make check-release-candidate-branch-tag-procedure` closes the candidate release branch procedure itself instead of only the downstream GA launch-gate child. Focused verification `make check-release-candidate-branch-tag-procedure` passed on the current commit, which closes this parent checkbox and leaves the next active item in document order as `Run the full pre-tag checklist on the candidate commit`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-candidate-branch-tag-procedure:",
        "\t@python3 scripts/checks/release/check_release_candidate_branch_tag_procedure.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-branch-tag-procedure line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-branch-tag-procedure line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-branch-tag-procedure line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-branch-tag-procedure line: {line}")

    for line in REQUIRED_GATE_PARENT_LINES:
        print(f"required_gate_parent={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 gate parent candidate-branch-tag-procedure line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing product Stage 9 candidate-branch-tag-procedure line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
