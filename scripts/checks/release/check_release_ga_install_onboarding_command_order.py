#!/usr/bin/env python3
"""Lock the GA docs-only onboarding command-order child to one exact candidate owner lane."""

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
    "## Canonical GA Install/Onboarding Docs-Only Command Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the exact docs-only prerequisite set and the exact docs-only command order for the public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` onboarding lane still remain archived on the same candidate commit, the already-closed product candidate child `record the exact docs-only commands and prerequisites used for that public candidate proof` remains explicit, and the GA launch gate records that same prerequisites-and-command-order lane instead of leaving it implied across separate product and release-governance notes.",
    "The current GA docs-only prerequisite and command-order proof bundle is exactly:",
    "1. `make check-release-candidate-clean-machine-onboarding`",
    "2. `docs/stages/stage9-product-release-todo.md` child `record the exact docs-only commands and prerequisites used for that public candidate proof`",
    "Treat `Stage 9 Candidate Clean-Machine Onboarding Proof`, `Release Host Prerequisites`, and the product candidate child `record the exact docs-only commands and prerequisites used for that public candidate proof` as the downstream prerequisite owners for that same candidate docs-only onboarding lane. This aggregate lane closes only the exact GA launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`; it does not replace the earlier launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit` or the later launch-gate child `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-install-onboarding-command-order` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-clean-machine-onboarding` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit.",
    "Run `make check-release-ga-install-onboarding-command-order` after editing Stage 9 release-governance docs, candidate clean-machine onboarding prerequisites, the product candidate onboarding command-order child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate docs-only onboarding command evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-install-onboarding-command-order` after editing Stage 9 release-governance docs, candidate clean-machine onboarding prerequisites, the product candidate onboarding command-order child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate docs-only onboarding command evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-installonboarding-docs-only-command-proof` as the canonical owner for the Stage 9 GA launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`: keep `make check-release-candidate-clean-machine-onboarding` green on the current candidate lane and keep the exact checked product child `record the exact docs-only commands and prerequisites used for that public candidate proof` explicit before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-install-onboarding-command-order:",
    "\t@$(MAKE) check-release-candidate-clean-machine-onboarding",
    "\t@python3 scripts/checks/release/check_release_ga_install_onboarding_command_order.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] install/onboarding validation",
    "    - [x] current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit",
    "    - [x] current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] Validate at least one clean-machine onboarding flow from docs only",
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

    print("Stage 9 GA docs-only onboarding prerequisites and command order stay locked to the candidate public-bundle lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
