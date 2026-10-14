#!/usr/bin/env python3
"""Check LT-026.5 observation vs portability/hard-RT claim wall."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-perf-claim-wall-2026-07-30.md"
GATE = ROOT / "docs/plan/vj-language-perf-regression-gate-integration-2026-07-30.md"
METRICS = ROOT / "docs/plan/vj-language-perf-regression-metrics-2026-07-30.md"
VARIATION = ROOT / "docs/plan/vj-language-perf-variation-policy-2026-07-30.md"
STORAGE = ROOT / "docs/plan/vj-language-perf-baseline-storage-2026-07-30.md"
GC_RT = ROOT / "docs/plan/vj-language-gc-realtime-contract-2026-07-29.md"
ENV = ROOT / "docs/plan/vj-language-product-perf-environment-2026-07-30.md"
RESULTS = ROOT / "docs/plan/vj-language-product-perf-results-2026-07-30.md"
GATE_SCRIPT = ROOT / "scripts/checks/language/check_vj_perf_regression_gate.py"


def main() -> int:
    errors: list[str] = []

    required_docs = (
        (CONTRACT, "026.5"),
        (GATE, "026.4"),
        (METRICS, "026.1"),
        (VARIATION, "026.3"),
        (STORAGE, "026.2"),
        (GC_RT, "FOUNDATION-012"),
        (ENV, "022.1"),
        (RESULTS, "022.5"),
        (GATE_SCRIPT, "gate script"),
    )
    for path, label in required_docs:
        if not path.is_file():
            errors.append(f"missing {label}: {path.relative_to(ROOT)}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-026.5",
            "026.4",
            "026.3",
            "026.2",
            "026.1",
            "027.3",
            "FOUNDATION-012",
            "022.1",
            "022.5",
            "Allowed observations",
            "Forbidden claims",
            "host-local",
            "portability",
            "hard-real-time",
            "QPS",
            "FPS",
            "Non-claim",
            "vm_run_real_s",
            "native_run_real_s",
        ):
            if phrase not in text:
                errors.append(f"026.5 contract missing: {phrase}")

        # Must not turn the gate into a hard-RT or portability promise.
        lowered = text.lower()
        for banned in (
            "guarantees hard-real-time",
            "portable performance guarantee",
            "hard-real-time pause bound from 026",
        ):
            if banned in lowered:
                errors.append(f"026.5 must not assert: {banned}")

    # Upstream docs must still point at 026.5 as the claim wall.
    for path, label in (
        (GATE, "026.4"),
        (METRICS, "026.1"),
        (VARIATION, "026.3"),
        (STORAGE, "026.2"),
    ):
        if path.is_file() and "026.5" not in path.read_text(encoding="utf-8"):
            errors.append(f"{label} must reference claim wall 026.5")

    if GATE_SCRIPT.is_file():
        script = GATE_SCRIPT.read_text(encoding="utf-8")
        if "check_vj_perf_claim_wall_contract.py" not in script:
            errors.append("026.4 gate script must invoke 026.5 claim-wall check")
        if "hard-real-time" not in script and "026.5" not in script:
            errors.append("gate script must acknowledge 026.5 claim separation")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ perf 026.5: claim wall documented")
    print("VJ perf 026.5: green gate ≠ portability / hard-RT / QPS")
    print("VJ perf 026.5: FOUNDATION-012 and 022.1/022.5 cross-linked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
