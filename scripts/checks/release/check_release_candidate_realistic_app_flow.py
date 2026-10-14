#!/usr/bin/env python3
"""
Lock the current Stage 9 realistic application proof to one explicit
candidate-evidence owner lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-candidate-realistic-app-flow:",
    "\t@python3 scripts/checks/release/check_release_candidate_realistic_app_flow.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "`express/run_small_prod_app_cycle` is the current realistic stdlib-backed application validation flow on a release-evidence lane beyond isolated function tests: it stays on the canonical `benchmarks/bench_express.cpp` C++ benchmark owner, runs the checked-in `benchmarks/express/smallProdAppBench.vj` workload, and remains RC/GA-blocking candidate evidence on the `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane instead of being demoted to perf-lab-only or generic benchmark residue.",
    "For the current Stage 9 product item `Validate at least one realistic application flow beyond examples`, the chosen candidate application proof stays on `express/run_small_prod_app_cycle` under that same canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane; do not substitute `examples/**`, helper-only regressions, or secondary smoke fixtures as the release-facing application proof without updating this owner and the focused checker in the same change.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- For the current Stage 9 product item `Validate at least one realistic application flow beyond examples`, keep the chosen candidate application proof on `express/run_small_prod_app_cycle` under the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane; do not substitute `examples/**`, helper-only regressions, or secondary smoke fixtures as the release-facing application proof without updating the same owner lane and checker together.",
    "- Run `make check-release-candidate-realistic-app-flow` after editing the current candidate application-proof wording, `benchmarks/bench_express.cpp` candidate-evidence ownership comments, or the Stage 9 queue child that names the chosen realistic application flow.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Validate at least one realistic application flow beyond examples",
    "  - [x] current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions",
    "  - [x] record the exact validation steps and observed result for that chosen flow in `docs/completed/stage9-release-candidate-evidence.md`",
)

REQUIRED_BENCH_LINES: tuple[str, ...] = (
    "// `express/run_small_prod_app_cycle` and",
    "// `express/run_nested_router_error_cycle` remain RC/GA-blocking candidate",
    "// Keep app/router composition plus handler/params coverage on the current",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "- Stage 9 realistic application flow validation steps:",
    "  1. `mkdir -p /tmp/vj-stage9-candidate-evidence`",
    "  2. `zig build bench-express -- -f json -o /tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json --baseline benchmarks/benchmark_express_cpp20.json`",
    "- Stage 9 realistic application flow observed result:",
    "  - Chosen flow: `express/run_small_prod_app_cycle`",
    "  - Observed output log: `/tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json`",
    "  - Observed status: `improved`",
    "  - Observed mean vs baseline: `892998350.40 ns` vs `2736545666.60 ns` (`-67.37%`)",
    "  - Current lane context: `express/run_nested_router_error_cycle` is `improved` at `864280966.60 ns` vs `2698126816.80 ns` (`-67.97%`); perf-lab watchpoint `express/run_router_profile_matrix` is `improved` at `2993413441.60 ns` vs `6142949391.80 ns` (`-51.27%`)",
    "- Realistic application flow validation log: `/tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json`",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    bench_text = (repo_root / "benchmarks/bench_express.cpp").read_text(encoding="utf-8", errors="ignore")
    archive_text = (repo_root / "docs/completed/stage9-release-candidate-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate realistic app-flow line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate realistic app-flow line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate realistic app-flow line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate realistic app-flow line: {line}")

    for line in REQUIRED_BENCH_LINES:
        print(f"required_bench={line}")
        if line not in bench_text:
            failures.append(f"missing benchmarks/bench_express.cpp candidate-app owner line: {line}")

    for line in REQUIRED_ARCHIVE_LINES:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing candidate evidence archive realistic-app line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
