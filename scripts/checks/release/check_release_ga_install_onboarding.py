#!/usr/bin/env python3
"""Lock the GA install/onboarding child to one exact candidate owner lane."""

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
    "## Canonical GA Install/Onboarding Candidate Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the exact candidate public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` onboarding path still reruns on the same candidate commit, the already-closed product candidate child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` remains explicit, and the GA launch gate records that same public-bundle onboarding lane instead of leaving install/onboarding evidence implied across separate product and launch-gate notes.",
    "The current GA install/onboarding proof bundle is exactly:",
    "1. `make check-release-candidate-clean-machine-onboarding`",
    "2. `docs/stages/stage9-product-release-todo.md` child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane`",
    "Treat `Stage 9 Candidate Clean-Machine Onboarding Proof`, `Release Host Prerequisites`, and the product candidate child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` as the downstream prerequisite owners for that same candidate public-bundle onboarding lane. This aggregate lane closes only the exact GA launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit`; it does not replace the separate launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit` or the later launch-gate child `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-install-onboarding` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-clean-machine-onboarding` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit.",
    "Run `make check-release-ga-install-onboarding` after editing Stage 9 release-governance docs, candidate clean-machine onboarding wording, the product candidate onboarding child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate onboarding evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-install-onboarding` after editing Stage 9 release-governance docs, candidate clean-machine onboarding wording, the product candidate onboarding child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate onboarding evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-installonboarding-candidate-proof` as the canonical owner for the Stage 9 GA launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit`: keep `make check-release-candidate-clean-machine-onboarding` green on the current candidate lane and keep the exact checked product child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` explicit before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-install-onboarding:",
    "\t@$(MAKE) check-release-candidate-clean-machine-onboarding",
    "\t@python3 scripts/checks/release/check_release_ga_install_onboarding.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] install/onboarding validation",
    "    - [x] current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit",
    "      - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `scripts/build/tooling/release_validate.sh`, and the maintained release/install owner lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-candidate-clean-machine-onboarding` already kept the same candidate public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` onboarding lane green on the current candidate commit, and the exact checked product child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` was already closed on that same shipped-bundle onboarding path.",
    "      - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the current launch-gate install/onboarding evidence back to the already-green candidate clean-machine onboarding owner, so `install/onboarding validation` remained an umbrella with no executable smallest child and left the current public-bundle onboarding proof implied across separate product and release-governance notes.",
    "      - `docs/stages/stage9-ga-launch-gate.md` now splits `install/onboarding validation` into exact child checkboxes, `docs/project/RELEASE.md` now adds `Canonical GA Install/Onboarding Candidate Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-install-onboarding`, and new focused checker `scripts/checks/release/check_release_ga_install_onboarding.py` now keeps `make check-release-candidate-clean-machine-onboarding` plus the exact checked product child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` aligned with this GA child so the launch gate cannot drift behind the maintained candidate onboarding lane.",
    "      - Focused verification `make check-release-ga-install-onboarding` passed on the current commit, which closes this child and leaves the next active child in document order as `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`.",
    "    - [x] current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] Validate at least one clean-machine onboarding flow from docs only",
    "  - [x] public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane",
    "  - [x] record the exact docs-only commands and prerequisites used for that public candidate proof",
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

    print("Stage 9 GA install/onboarding evidence stays locked to the candidate public-bundle onboarding lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
