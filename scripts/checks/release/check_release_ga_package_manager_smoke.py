#!/usr/bin/env python3
"""Lock the GA package-manager smoke child to one exact candidate owner lane."""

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
    "## Canonical GA Package-Manager Smoke Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate `vjpm` smoke path remains archived on the same candidate commit`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the exact candidate `vjpm` smoke path still reruns on the same candidate commit, the already-closed product candidate child `rerun package-manager smoke on the candidate` remains explicit, and the GA launch gate records that same auxiliary-tool smoke lane instead of leaving package-manager smoke evidence implied across separate product and launch-gate notes.",
    "The current GA package-manager smoke proof bundle is exactly:",
    "1. `make check-release-vjpm-candidate-smoke`",
    "2. `docs/stages/stage9-product-release-todo.md` child `rerun package-manager smoke on the candidate`",
    "Treat `Stage 9 Minimum Candidate VJPM Smoke Path`, the canonical pre-tag command sequence, and the product candidate child `rerun package-manager smoke on the candidate` as the downstream prerequisite owners for that same candidate auxiliary-tool smoke lane. This aggregate lane closes only the exact GA launch-gate child `current candidate `vjpm` smoke path remains archived on the same candidate commit`; it does not replace the separate launch-gate children `release build(s)`, `install/onboarding validation`, or `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-package-manager-smoke` as the focused combined proof for this GA child: it must rerun `make check-release-vjpm-candidate-smoke` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate `vjpm` smoke path remains archived on the same candidate commit.",
    "Run `make check-release-ga-package-manager-smoke` after editing Stage 9 release-governance docs, candidate `vjpm` smoke wording, the product candidate smoke child, GA launch-gate package-manager smoke wording, or contributor-facing guidance about launch-gate auxiliary-tool smoke evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-package-manager-smoke` after editing Stage 9 release-governance docs, candidate `vjpm` smoke wording, the product candidate smoke child, GA launch-gate package-manager smoke wording, or contributor-facing guidance about launch-gate auxiliary-tool smoke evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-packagemanager-smoke-proof` as the canonical owner for the Stage 9 GA launch-gate child `current candidate `vjpm` smoke path remains archived on the same candidate commit`: keep `make check-release-vjpm-candidate-smoke` green on the current candidate lane and keep the exact checked product child `rerun package-manager smoke on the candidate` explicit before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-package-manager-smoke:",
    "\t@$(MAKE) check-release-vjpm-candidate-smoke",
    "\t@python3 scripts/checks/release/check_release_ga_package_manager_smoke.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] package-manager smoke tests",
    "    - [x] current candidate `vjpm` smoke path remains archived on the same candidate commit",
    "      - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `src/package/vjpm.cpp` and `src/package/package.cpp` and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-vjpm-candidate-smoke` already kept the same candidate `zig build vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjpm --version`, and `$VJ_ARTIFACT_ROOT/bin/vjpm --help` lane green on the current candidate commit, and the exact checked product child `rerun package-manager smoke on the candidate` was already closed on that same shipped auxiliary-tool smoke path.",
    "      - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the current launch-gate package-manager smoke evidence back to the already-green candidate `vjpm` smoke owner, so `package-manager smoke tests` remained an umbrella with no executable smallest child and left the candidate `vjpm` smoke proof implied across separate product and release-governance notes.",
    "      - `docs/project/RELEASE.md` now adds `Canonical GA Package-Manager Smoke Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-package-manager-smoke`, and new focused checker `scripts/checks/release/check_release_ga_package_manager_smoke.py` now keeps `make check-release-vjpm-candidate-smoke` plus the exact checked product child `rerun package-manager smoke on the candidate` aligned with this GA child so the launch gate cannot drift behind the maintained candidate auxiliary-tool smoke lane.",
    "      - Focused verification `make check-release-ga-package-manager-smoke` passed on the current commit, which closes this child, closes the parent `package-manager smoke tests`, and leaves the next active item in document order as `install/onboarding validation`.",
)

REQUIRED_PRODUCT_LINES = (
    "  - [x] rerun package-manager smoke on the candidate",
    "`docs/project/RELEASE.md` now states directly that `Stage 9 Minimum Candidate VJPM Smoke Path` is the owner for this candidate child, `scripts/checks/release/check_release_vjpm_candidate_smoke.py` now requires that binding, and the actual candidate smoke path was rerun on the current commit with `zig build vjpm`, `./$VJ_ARTIFACT_ROOT/bin/vjpm --version`, and `./$VJ_ARTIFACT_ROOT/bin/vjpm --help` all passing on the same maintained source lane. This closes the child `rerun package-manager smoke on the candidate` and leaves the next active child in document order as `rerun declared release build matrix on the candidate`.",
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

    print("Stage 9 GA package-manager smoke evidence stays locked to the candidate auxiliary-tool smoke lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
