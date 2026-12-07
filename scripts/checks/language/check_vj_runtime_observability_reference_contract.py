#!/usr/bin/env python3
"""Check LT-027.2 runtime observability reference is published."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
REF = ROOT / "docs/reference/vj-runtime-observability.md"
LANG_REF = ROOT / "docs/reference/language-reference.md"
GC_VJ = ROOT / "engine/vj/cpp/std/gc.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (REF, "027.2 reference"),
        (LANG_REF, "language-reference"),
        (GC_VJ, "engine/vj/cpp/std/gc.vj"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if REF.is_file():
        text = REF.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-027.2",
            "std.gc",
            "exportReport",
            "vj.gc.diagnostic.v1",
            "heapBytes",
            "lastGcTimeUs",
            "Non-claims",
            "hard-real-time",
            "026.5",
            "027.3",
            "FOUNDATION-012",
            "make check-vj-product-perf-gate",
            "check_vj_stage_three_perf_gc_evidence.py",
            "import gc from \"std.gc\"",
            "read-only",
        ):
            if phrase not in text:
                errors.append(f"observability reference missing: {phrase}")

    if LANG_REF.is_file():
        lang = LANG_REF.read_text(encoding="utf-8")
        for phrase in (
            "| `std.gc` |",
            "vj-runtime-observability.md",
            "Read-only GC diagnostics",
        ):
            if phrase not in lang:
                errors.append(f"language-reference missing: {phrase}")

    if GC_VJ.is_file():
        gc = GC_VJ.read_text(encoding="utf-8")
        for phrase in ("export func heapBytes", "export func exportReport", "_gc_metric"):
            if phrase not in gc:
                errors.append(f"std.gc missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ runtime observability: public reference published")
    print("VJ runtime observability: language-reference links std.gc")
    print("VJ runtime observability: hard-real-time non-claims present")
    return 0


if __name__ == "__main__":
    sys.exit(main())
