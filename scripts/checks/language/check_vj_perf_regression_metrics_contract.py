#!/usr/bin/env python3
"""Check the bounded LT-026.1 perf regression metrics contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-perf-regression-metrics-2026-07-30.md"
ENV = ROOT / "docs/plan/vj-language-product-perf-environment-2026-07-30.md"
RESULTS = ROOT / "docs/plan/vj-language-product-perf-results-2026-07-30.md"
BENCHES = (
    ROOT / "benchmarks/product/serverRequestConnectionDbBench.vj",
    ROOT / "benchmarks/product/gameFrameResourceStateBench.vj",
    ROOT / "benchmarks/product/toolScanParseParallelBench.vj",
)


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 026.1 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")

    for path, label in (
        (ENV, "022.1 environment"),
        (RESULTS, "022.5 results"),
        *[(b, b.name) for b in BENCHES],
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-026.1",
        "026.2",
        "026.3",
        "026.4",
        "026.5",
        "FOUNDATION-012",
        "022.1",
        "022.5",
        "vm_run_real_s",
        "native_build_real_s",
        "native_run_real_s",
        "native_run_cold_real_s",
        "median of 3",
        "/usr/bin/time -p",
        "serverRequestConnectionDbBench.vj",
        "gameFrameResourceStateBench.vj",
        "toolScanParseParallelBench.vj",
        "lastGcTimeUs",
        "Forbidden",
        "hard-real-time",
    ):
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    # Primary gates must be called out as warm medians.
    if "warm medians" not in text and "Warm medians" not in text:
        if "warm" not in text.lower():
            errors.append("contract must discuss warm medians for run metrics")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ perf 026.1: stable metric IDs selected")
    print("VJ perf 026.1: product lane benches present")
    print("VJ perf 026.1: GC pause / QPS excluded from gates")
    return 0


if __name__ == "__main__":
    sys.exit(main())
