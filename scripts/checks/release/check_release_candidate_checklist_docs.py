#!/usr/bin/env python3
"""Lock the Stage 9 GA candidate-checklist parent to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical Candidate Checklist Documentation Proof",
    "Use this block as the single release-governance owner for when the Stage 9 GA-gate parent `Define the exact command checklist for a candidate commit` is actually closed and for the Stage 9 GA exit-evidence child `candidate release checklist is runnable from docs`.",
    "For Stage 9, this parent is closed only when the same candidate lane keeps the documented candidate procedure, the declared candidate gate bundle, and the full candidate pre-tag checklist green together on one maintained proof path instead of leaving the current candidate checklist implied across separate child notes or neighboring owner sections.",
    "The current candidate-checklist documentation bundle is exactly:",
    "1. `make check-release-candidate-procedure`",
    "2. `make check-release-candidate-declared-gates`",
    "3. `make check-release-full-pre-tag-checklist`",
    "Treat `Canonical Candidate Procedure Documentation Proof`, `Canonical Candidate Declared Gates Proof`, and `Canonical Full Candidate Pre-Tag Checklist Proof` as the downstream prerequisite owners for those three same-candidate checklist lanes. This aggregate lane closes only the exact Stage 9 GA-gate parent `Define the exact command checklist for a candidate commit` plus the exact GA exit-evidence child `candidate release checklist is runnable from docs`; it does not replace the later sibling launch-gate parents `Run and archive evidence for:` or `Define who can approve a public tag and what evidence they must review`.",
    "Treat `make check-release-candidate-checklist-docs` as the focused combined proof for this parent: it must rerun the three checklist commands above against the same candidate commit before Stage 9 may claim that the candidate command checklist itself is fully documented and runnable from the checked-in docs.",
    "Run `make check-release-candidate-checklist-docs` after editing this section, candidate procedure wording, declared gate wording, full pre-tag checklist wording, or contributor-facing wording about which command checklist lanes must stay green together on the same candidate commit.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-checklist-docs` after editing Stage 9 release-governance docs, candidate procedure wording, declared gate wording, full pre-tag checklist wording, or contributor-facing wording about which candidate-checklist lanes must stay green together on the same candidate commit.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-checklist-documentation-proof` as the canonical owner for the Stage 9 GA-gate parent `Define the exact command checklist for a candidate commit` and the GA exit-evidence child `candidate release checklist is runnable from docs`: keep `make check-release-candidate-procedure`, `make check-release-candidate-declared-gates`, and `make check-release-full-pre-tag-checklist` green together on the same candidate commit before claiming either lane is closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-candidate-checklist-docs:",
    "\t@$(MAKE) check-release-candidate-procedure",
    "\t@$(MAKE) check-release-candidate-declared-gates",
    "\t@$(MAKE) check-release-full-pre-tag-checklist",
    "\t@python3 scripts/checks/release/check_release_candidate_checklist_docs.py",
)

REQUIRED_GA_GATE_LINES = (
    "- [x] Define the exact command checklist for a candidate commit",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate-governance checklist lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the exact child lanes `candidate procedure is documented`, `candidate commit has passed all declared gates`, and `full pre-tag checklist is runnable on the candidate commit` were already green on the same candidate path, but this GA launch-gate parent still had no single maintained proof lane tying those three checklist lanes together.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Candidate Checklist Documentation Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-checklist-docs`, and new focused checker `scripts/checks/release/check_release_candidate_checklist_docs.py` now keeps `make check-release-candidate-procedure`, `make check-release-candidate-declared-gates`, and `make check-release-full-pre-tag-checklist` green together so this parent closes on one maintained candidate-docs proof lane instead of remaining a prose-only umbrella.",
    "  - Focused verification `make check-release-candidate-checklist-docs` passed on the current commit, which closes this parent and leaves the next active item in document order as `Run and archive evidence for:`.",
    "- [x] candidate release checklist is runnable from docs",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate-governance checklist lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-candidate-checklist-docs` already kept the documented candidate procedure, declared candidate gate bundle, and full pre-tag checklist green together on the same candidate lane, but this exact GA exit-evidence child still had no single maintained proof lane tying that runnable docs checklist back to the checked-in owner path.",
    "  - `docs/project/RELEASE.md` now also treats `Canonical Candidate Checklist Documentation Proof` as the canonical owner for this exact GA exit-evidence child, `docs/CONTRIBUTING.md` routes contributor-facing edits through that same owner, and `scripts/checks/release/check_release_candidate_checklist_docs.py` now requires this checked GA line too so `make check-release-candidate-checklist-docs` closes the runnable-docs exit lane itself instead of leaving it behind the earlier GA checklist parent.",
    "  - Focused verification `make check-release-candidate-checklist-docs` passed on the current commit, which closes this child and leaves the next active item in document order as `evidence bundle exists for a candidate commit`.",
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

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate checklist documentation stays locked to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
