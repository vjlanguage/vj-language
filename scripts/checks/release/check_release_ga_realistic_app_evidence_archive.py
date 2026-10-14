#!/usr/bin/env python3
"""Lock the GA realistic-application archive-record child to one exact proof lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical GA Realistic Application Evidence Archive Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``.",
    "For the current Stage 9 GA launch gate, this child is closed only when the realistic application proof stays on the already-checked `express/run_small_prod_app_cycle` candidate lane, the same candidate archive still records the exact validation steps plus observed result for that flow in `docs/completed/stage9-release-candidate-evidence.md`, and the GA launch gate keeps that archive-record lane explicit instead of leaving it implied across the candidate archive and product queue.",
    "The current GA realistic application archive proof bundle is exactly:",
    "1. `make check-release-candidate-realistic-app-flow`",
    "2. `make check-release-candidate-evidence-archive-contents`",
    "Treat `Stage 9 realistic application flow validation steps`, `Stage 9 realistic application flow observed result`, `Realistic application flow validation log`, and `Canonical Candidate Evidence Archive Contents Proof` as the downstream prerequisite owners for that same GA archive-record lane. This aggregate lane closes only the exact GA launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``; it does not replace the earlier GA child that keeps the realistic application proof on the maintained candidate benchmark lane.",
    "Treat `make check-release-ga-realistic-app-evidence-archive` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-realistic-app-flow`, rerun `make check-release-candidate-evidence-archive-contents`, and keep the checked realistic-application archive record aligned before the GA launch gate may claim that the current candidate realistic application proof is archived explicitly enough for launch review.",
    "Run `make check-release-ga-realistic-app-evidence-archive` after editing Stage 9 release-governance docs, realistic-application archive wording, `docs/completed/stage9-release-candidate-evidence.md`, GA launch-gate realistic-application wording, or contributor-facing guidance about realistic-application archive evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-realistic-app-evidence-archive` after editing Stage 9 release-governance docs, realistic-application archive wording, `docs/completed/stage9-release-candidate-evidence.md`, GA launch-gate realistic-application wording, or contributor-facing guidance about realistic-application archive evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-realistic-application-evidence-archive-proof` as the canonical owner for the Stage 9 GA launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``: keep `make check-release-candidate-realistic-app-flow` and `make check-release-candidate-evidence-archive-contents` green together on the current candidate lane before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-realistic-app-evidence-archive:",
    "\t@$(MAKE) check-release-candidate-realistic-app-flow",
    "\t@$(MAKE) check-release-candidate-evidence-archive-contents",
    "\t@python3 scripts/checks/release/check_release_ga_realistic_app_evidence_archive.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] one realistic non-trivial application flow",
    "    - [x] current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions",
    "    - [x] current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md`",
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

    print("Stage 9 GA realistic-application archive evidence stays locked to the candidate archive lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
