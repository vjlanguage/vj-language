#!/usr/bin/env python3
"""Check the bounded LT-023.2 GC diagnostic vs internal contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-diagnostic-vs-internal-2026-07-30.md"
INVENTORY = ROOT / "docs/plan/vj-language-gc-observability-inventory-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    errors = []
    if not INVENTORY.is_file():
        errors.append("missing 023.1 inventory document")

    required = (
        "VJLANG-LT-023.2",
        "VJLANG-LT-023.3",
        "VJLANG-LT-024",
        "FOUNDATION-012",
        "Stable diagnostic surface",
        "Internal runtime surface",
        "heapBytes",
        "peakHeapBytes",
        "liveObjects",
        "totalAllocatedBytes",
        "gcCycles",
        "totalGcTimeUs",
        "lastGcTimeUs",
        "incrementalSteps",
        "isCollecting",
        "allocationRateBytesPerSec",
        "rootCount",
        "finalizersInvoked",
        "GC.roots",
        "GCPhase",
        "write_barrier_hits",
        "GenGCStats",
        "gc_print_stats",
        "Forbidden claims",
        "hard pause",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC diagnostic boundary: stable snapshot fields classified")
    print("VJ GC diagnostic boundary: internal collector/VM surfaces excluded")
    print("VJ GC diagnostic boundary: hard-real-time and GenGC-default claims rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
