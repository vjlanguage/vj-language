#!/usr/bin/env python3
"""Lock the GA realistic-application child to one exact candidate owner lane."""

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
    "## Canonical GA Realistic Application Flow Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the exact realistic application proof still stays on `express/run_small_prod_app_cycle` under the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, the already-closed product candidate child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions` remains explicit, and the GA launch gate records that same candidate realistic-application lane instead of leaving it implied across separate product and release-governance notes.",
    "The current GA realistic application proof bundle is exactly:",
    "1. `make check-release-candidate-realistic-app-flow`",
    "2. `docs/stages/stage9-product-release-todo.md` child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`",
    "Treat `Stage 9 realistic application flow validation steps`, `Stage 9 realistic application flow observed result`, and the product candidate child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions` as the downstream prerequisite owners for that same GA realistic-application lane. This aggregate lane closes only the exact GA launch-gate child `current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`; it does not replace the later launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``.",
    "Treat `make check-release-ga-realistic-app-flow` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-realistic-app-flow` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate realistic application proof stays on the maintained candidate lane.",
    "Run `make check-release-ga-realistic-app-flow` after editing Stage 9 release-governance docs, candidate realistic-application wording, the product candidate realistic-application child, GA launch-gate realistic-application wording, or contributor-facing guidance about launch-gate realistic-application evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-realistic-app-flow` after editing Stage 9 release-governance docs, candidate realistic-application wording, the product candidate realistic-application child, GA launch-gate realistic-application wording, or contributor-facing guidance about launch-gate realistic-application evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-realistic-application-flow-proof` as the canonical owner for the Stage 9 GA launch-gate child `current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`: keep `make check-release-candidate-realistic-app-flow` green on the current candidate lane and keep the exact checked product child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions` explicit before treating this GA child as closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-realistic-app-flow:",
    "\t@$(MAKE) check-release-candidate-realistic-app-flow",
    "\t@python3 scripts/checks/release/check_release_ga_realistic_app_flow.py",
)

REQUIRED_GA_GATE_LINES = (
    "  - [x] one realistic non-trivial application flow",
    "    - [x] current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions",
    "    - [x] current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md`",
)

REQUIRED_PRODUCT_LINES = (
    "- [x] Validate at least one realistic application flow beyond examples",
    "  - [x] current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions",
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

    print("Stage 9 GA realistic-application proof stays locked to the candidate benchmark lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
