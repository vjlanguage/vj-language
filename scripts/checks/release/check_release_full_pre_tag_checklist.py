#!/usr/bin/env python3
"""Lock the Stage 9 full candidate pre-tag checklist to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"
PRODUCT_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical Full Candidate Pre-Tag Checklist Proof",
    "Use this block as the single release-governance owner for when the Stage 9 product parent `Run the full pre-tag checklist on the candidate commit` is actually closed.",
    "For Stage 9, this parent is closed only when the same candidate commit keeps the declared candidate test/build rerun bundle, the native-host release artifact/install/smoke validation lane, and the docs/version/changelog consistency lane green together on one maintained proof path instead of leaving the full pre-tag checklist implied across separate child notes or older loop history.",
    "The current full candidate pre-tag checklist bundle is exactly:",
    "1. `make check-release-candidate-test-build-gates`",
    "2. `make release-validate`",
    "3. `make check-release-version-consistency`",
    "4. `make check-release-prep-changelog-readiness`",
    "Treat `Canonical Candidate Test/Build Gate Rerun`, `Canonical Release Validation Entry Point`, `Canonical Version Consistency Checks`, and `Canonical Release-Prep Changelog Readiness` as the downstream prerequisite owners for those four same-candidate checks. This aggregate lane closes only the exact Stage 9 parent `Run the full pre-tag checklist on the candidate commit`; it does not replace later sibling items such as the scoped release tracker, final-candidate workaround review, or the final GA tag sequencing lanes.",
    "Treat `make check-release-full-pre-tag-checklist` as the focused combined proof for this parent: it must rerun the four checklist commands above against the same candidate commit before Stage 9 may claim that the full pre-tag checklist itself is complete.",
    "Run `make check-release-full-pre-tag-checklist` after editing this section, candidate checklist wording, release-validation wording, docs/version/changelog readiness wording, or contributor-facing wording about which pre-tag checks must stay green together on the same candidate commit.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-full-pre-tag-checklist` after editing Stage 9 release-governance docs, candidate checklist wording, release-validation wording, docs/version/changelog readiness wording, or contributor-facing wording about which pre-tag checks must stay green together on the same candidate commit.",
    "- Treat `docs/project/RELEASE.md#canonical-full-candidate-pre-tag-checklist-proof` as the canonical owner for the Stage 9 product parent `Run the full pre-tag checklist on the candidate commit`: keep `make check-release-candidate-test-build-gates`, `make release-validate`, `make check-release-version-consistency`, and `make check-release-prep-changelog-readiness` green together on the same candidate commit before claiming that parent is closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-full-pre-tag-checklist:",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@$(MAKE) release-validate",
    "\t@$(MAKE) check-release-version-consistency",
    "\t@$(MAKE) check-release-prep-changelog-readiness",
    "\t@python3 scripts/checks/release/check_release_full_pre_tag_checklist.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] full pre-tag checklist is runnable on the candidate commit",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate-governance full-pre-tag-checklist owner lanes and ruled out because the remaining blocker was proof-lane scope rather than another compiler/runtime defect: the exact GA child already depended on the same candidate test/build rerun lane, the native-host `make release-validate` artifact/install/smoke lane, and the docs/version/changelog consistency lane, but the maintained release-validation entrypoint had drifted wider than its native-host artifact remit by rerunning the separate long-lane release proof inside `scripts/build/tooling/release_validate.sh`.",
    "    - `scripts/build/tooling/release_validate.sh`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, and `scripts/checks/release/check_release_validation_sequence.py` now keep `make release-validate` limited to the canonical native-host release-policy/build/smoke lane instead of re-running `make check-release-long-lane`, and `scripts/checks/release/check_release_full_pre_tag_checklist.py` now also requires this exact checked GA child so `make check-release-full-pre-tag-checklist` closes the candidate-commit checklist lane itself instead of leaving the later GA gate open behind the maintained product owner.",
    "    - Focused verification `make check-release-full-pre-tag-checklist` passed on the current commit, which closes this child and leaves the parent `Define the exact command checklist for a candidate commit` still open until one aggregate closure lane ties the three checklist children together.",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] Run the full pre-tag checklist on the candidate commit",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and the maintained candidate-governance lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the candidate test/build rerun child, the native-host release artifact/install/smoke child, and the docs/version/changelog consistency child were already green on the same candidate lane, but this exact Stage 9 product parent still lacked one aggregate proof tying those same-candidate checks together.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Full Candidate Pre-Tag Checklist Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-full-pre-tag-checklist`, and new focused checker `scripts/checks/release/check_release_full_pre_tag_checklist.py` now keeps `make check-release-candidate-test-build-gates`, `make release-validate`, `make check-release-version-consistency`, and `make check-release-prep-changelog-readiness` green together so this parent cannot drift behind its already-closed child lanes.",
    "  - Focused verification `make check-release-full-pre-tag-checklist` passed on the current commit, which closes this parent and leaves the next active child in document order as `confirm zero open P0 issues in the scoped GA tracker`.",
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
    require_lines(PRODUCT_DOC.read_text(), REQUIRED_PRODUCT_LINES, failures, "product line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 full candidate pre-tag checklist stays locked to one exact owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
