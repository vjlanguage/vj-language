#!/usr/bin/env python3
"""Lock the Stage 9 candidate declared-gates closure lane to one exact owner."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical Candidate Declared Gates Proof",
    "Use this block as the single release-governance owner for when the Stage 9 product child `candidate commit has passed all declared gates` is actually closed.",
    "For Stage 9, this child is closed only when the same candidate commit keeps every currently declared candidate gate green on one maintained proof lane instead of leaving that claim implied across separate policy sections, older loop notes, or partial reruns from different candidate tips.",
    "The current declared candidate gate bundle is exactly:",
    "1. `make check-release-candidate-test-build-gates`",
    "2. `make check-release-vjpm-candidate-smoke`",
    "3. `make check-release-candidate-build-matrix`",
    "4. `zig build candidate-release-matrix`",
    "5. `make check-release-prep-compatibility-artifact-readiness`",
    "6. `make release-validate`",
    "Treat `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release Validation Entry Point` as the downstream prerequisite owners for those individual gates. This aggregate lane closes only the exact Stage 9 child `candidate commit has passed all declared gates`; it does not replace the separate sibling children `release identity is consistent across tag, docs, binaries, and notes` or `GA tag is the final step, not the start of validation`.",
    "Treat `make check-release-candidate-declared-gates` as the focused combined proof for this child: it must rerun the six gate commands above against the same candidate commit before Stage 9 may claim that the candidate gate bundle itself is fully passed.",
    "Run `make check-release-candidate-declared-gates` after editing this section, candidate gate wording, the release-procedure pre-tag command lane, or contributor-facing wording about which declared gates must all pass on the same candidate commit so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-declared-gates` after editing Stage 9 release-governance docs, candidate gate wording, the pre-tag command lane, or contributor-facing wording about which declared candidate gates must all pass on the same commit.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-declared-gates-proof` as the canonical owner for the Stage 9 product child `candidate commit has passed all declared gates`: keep `make check-release-candidate-test-build-gates`, `make check-release-vjpm-candidate-smoke`, `make check-release-candidate-build-matrix`, `zig build candidate-release-matrix`, `make check-release-prep-compatibility-artifact-readiness`, and `make release-validate` green together on the same candidate commit before claiming that child is closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-candidate-declared-gates:",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@$(MAKE) check-release-vjpm-candidate-smoke",
    "\t@$(MAKE) check-release-candidate-build-matrix",
    "\t@$(VJ_BUILD) candidate-release-matrix",
    "\t@$(MAKE) check-release-prep-compatibility-artifact-readiness",
    "\t@$(MAKE) release-validate",
    "\t@python3 scripts/checks/release/check_release_candidate_declared_gates.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] candidate commit has passed all declared gates",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate-governance declared-gates lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the candidate test/build rerun bundle, candidate smoke/build-matrix lane, compatibility/artifact-readiness lane, and native-host release-validation lane were already green on the same candidate path, but this exact GA launch-gate child still had no maintained closure note tying those declared gates together.",
    "    - `docs/stages/stage9-ga-launch-gate.md` now marks this exact child closed, and `scripts/checks/release/check_release_candidate_declared_gates.py` now also requires that checked GA launch-gate child so `make check-release-candidate-declared-gates` closes the active declared-gates lane itself instead of leaving the later GA checklist behind the maintained product/release-governance owner.",
    "    - Focused verification `make check-release-candidate-declared-gates` passed on the current commit, which closes this child and leaves the next active child in document order as `full pre-tag checklist is runnable on the candidate commit`.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] candidate commit has passed all declared gates",
    "`docs/project/RELEASE.md` now adds `Canonical Candidate Declared Gates Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-declared-gates`, and new focused checker `scripts/checks/release/check_release_candidate_declared_gates.py` now keeps `make check-release-candidate-test-build-gates`, `make check-release-vjpm-candidate-smoke`, `make check-release-candidate-build-matrix`, `zig build candidate-release-matrix`, `make check-release-prep-compatibility-artifact-readiness`, and `make release-validate` aligned on one maintained proof lane.",
    "Focused verification `make check-release-candidate-declared-gates` passed on the current commit, which closes this child and leaves the next active child in document order as `release identity is consistent across tag, docs, binaries, and notes`.",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(GA_GATE_DOC.read_text(), REQUIRED_GA_GATE_LINES, failures, "GA gate line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate declared-gates closure stays locked to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
