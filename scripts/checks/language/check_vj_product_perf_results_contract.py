#!/usr/bin/env python3
"""Check the bounded LT-022.5 product performance results contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-product-perf-results-2026-07-30.md"
BENCHES = (
    ROOT / "benchmarks/product/serverRequestConnectionDbBench.vj",
    ROOT / "benchmarks/product/gameFrameResourceStateBench.vj",
    ROOT / "benchmarks/product/toolScanParseParallelBench.vj",
)


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-022.5",
        "VJLANG-LT-026",
        "dateUtc",
        "hostOs",
        "hostArch",
        "buildMode",
        "vjVersion",
        "serverRequestConnectionDbBench.vj",
        "gameFrameResourceStateBench.vj",
        "toolScanParseParallelBench.vj",
        "/usr/bin/time -p",
        "median `real`",
        "Allowed variation policy",
        "Startup-dominated floor",
        "Warm re-run band",
        "Cold vs warm",
        "QPS/FPS",
        "hard-real-time",
        "Results (median `real`, seconds)",
        "0.04",
    )
    errors = [f"contract missing: {p}" for p in required if p not in text]
    for bench in BENCHES:
        if not bench.is_file():
            errors.append(f"benchmark missing: {bench.name}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ product perf results: environment and median tables recorded")
    print("VJ product perf results: cold/warm native distinction recorded")
    print("VJ product perf results: allowed variation policy recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
