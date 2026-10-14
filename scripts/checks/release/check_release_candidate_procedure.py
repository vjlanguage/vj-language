#!/usr/bin/env python3
"""
Lock the Stage 9 candidate procedure documentation lane to one canonical proof.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Procedure Documentation Proof",
    "Use this block as the single release-governance owner for when the Stage 9 GA-gate child `candidate procedure is documented` is actually closed.",
    "For Stage 9, this child is closed only when the repo keeps one documented candidate lane from the stage-owned branch/tag source, through the same-candidate test/build rerun bundle, through the exact pre-tag command sequence required before a candidate tag or release draft is treated as ready.",
    "Treat `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Candidate Test/Build Gate Rerun`, and `Canonical Pre-Tag Command Sequence` as the three downstream owner lanes that must stay aligned for this child.",
    "This aggregate lane does not close the separate sibling children `evidence bundle location and required contents are defined` or `archived evidence is reviewed before final tag approval`; those stay open until their own owners and proofs are green.",
    "Treat `make check-release-candidate-procedure` as the focused combined proof for this child: it must rerun `make check-release-candidate-branch-tag-procedure`, `make check-release-candidate-test-build-gates`, and `make check-release-pre-tag-commands` before Stage 9 may claim that the candidate procedure itself is documented.",
    "Run `make check-release-candidate-procedure` after editing this section, candidate branch/tag wording, candidate test/build gate wording, the pre-tag command lane, or contributor-facing Stage 9 candidate-procedure wording so this child stays executable instead of spreading across separate prose-only owners.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-procedure` after editing Stage 9 release-governance docs, candidate branch/tag wording, candidate test/build gate wording, the pre-tag command lane, or contributor-facing candidate-procedure wording.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-procedure-documentation-proof` as the canonical owner for the Stage 9 GA-gate child `candidate procedure is documented`: keep the end-to-end branch/tag lane, the candidate test/build rerun bundle, and the runnable pre-tag command sequence green together before claiming that child is closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] candidate procedure is documented",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained release-governance candidate-procedure lanes and ruled out because the blocker was governance-only rather than another compiler/runtime defect: the repo already had separate owner lanes for the end-to-end candidate branch/tag flow, the same-candidate test/build rerun bundle, and the runnable pre-tag command sequence, but this GA launch-gate item still had no executable smallest child tying those three lanes together on the current candidate path. `docs/stages/stage9-ga-launch-gate.md` now splits this umbrella into exact child checkboxes, and the maintained owner `Canonical Candidate Procedure Documentation Proof` plus focused checker `scripts/checks/release/check_release_candidate_procedure.py` now keep `make check-release-candidate-procedure` bound to this exact GA child so the candidate procedure itself stays documented on one maintained proof lane instead of relying on scattered owner notes. Focused verification `make check-release-candidate-procedure` passed on the current commit, which closes this child checkbox and leaves the next active child in document order as `candidate commit has passed all declared gates`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-candidate-procedure:",
    "\t@$(MAKE) check-release-candidate-branch-tag-procedure",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@$(MAKE) check-release-pre-tag-commands",
    "\t@python3 scripts/checks/release/check_release_candidate_procedure.py",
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
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-procedure line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-procedure line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-procedure line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-procedure line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
