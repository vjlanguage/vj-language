#!/usr/bin/env python3
"""Fail-closed gate for stdlib layering / deferred triage (STDLIB-LAYER-001)."""

from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[4]
CONTRACT = ROOT / "docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md"
DEFERRED = ROOT / "docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md"
LT = ROOT / "docs/plan/vj-language-foundation-long-term-tasklist-2026-07-29.md"
STAGE5 = ROOT / "docs/completed/vj-language-stage-five-acceptance-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print(f"ERROR: missing {CONTRACT}")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-STDLIB-LAYER-001",
        "VJLANG-STDLIB-LAYER-002",
        "VJLANG-STDLIB-LAYER-003",
        "L0",
        "L1",
        "L2",
        "L3",
        "L4",
        "Driver SPI",
        "SQLite",
        "PostgreSQL/MySQL",
        "Public `std.args`",
        "Public `std.log`",
        "Public `std.fs` open file/dir handles",
        "First-class `Bytes`",
        "resolveWithin",
        "seeded PRNG",
        "002.1 Implement public `std.args`",
        "no in-tree PG/MySQL",
        "async`/`await`",
        "check_vj_stdlib_layering_deferred_triage_contract.py",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"triage contract missing: {phrase}")

    for path, phrases in (
        (
            DEFERRED,
            (
                "VJLANG-STDLIB-LAYER",
                "stdlib layering",
                "Driver SPI",
                "ecosystem",
            ),
        ),
        (
            LT,
            (
                "VJLANG-STDLIB-LAYER-003",
                "vj-language-stdlib-layering-deferred-triage-2026-07-30.md",
            ),
        ),
        (
            STAGE5,
            (
                "VJLANG-STDLIB-LAYER",
                "stdlib layering",
                "LAYER-003",
            ),
        ),
    ):
        if not path.is_file():
            errors.append(f"sync target missing: {path.name}")
            continue
        body = path.read_text(encoding="utf-8")
        for phrase in phrases:
            if phrase not in body:
                errors.append(f"{path.name} missing sync phrase: {phrase}")

    if "002.1 Implement public `std.args`" not in text or "- [x] **002.1" not in text:
        errors.append("triage contract missing completed 002.1 checkbox")
    if "002.2 Implement public `std.log`" not in text or "- [x] **002.2" not in text:
        errors.append("triage contract missing completed 002.2 checkbox")
    if "- [x] **002.3" not in text or "check_vj_std_fs_handles.sh" not in text:
        errors.append("triage contract missing completed 002.3 evidence")
    if "- [x] **002.4" not in text or "check_vj_std_bytes.sh" not in text:
        errors.append("triage contract missing completed 002.4 evidence")
    if "- [x] **002.5" not in text or "check_vj_std_path_resolve_within.sh" not in text:
        errors.append("triage contract missing completed 002.5 evidence")
    if "- [x] **002.6" not in text or "check_vj_std_math_prng.sh" not in text:
        errors.append("triage contract missing completed 002.6 evidence")
    if "- [x] **003.1" not in text or "check_vj_database_driver_spi_contract.py" not in text:
        errors.append("triage contract missing completed 003.1 evidence")
    if "- [x] **003.2" not in text or "check_vj_std_db_pool_statement.sh" not in text:
        errors.append("triage contract missing completed 003.2 evidence")
    if "- [x] **003.3" not in text or "check_vj_database_spi_fixture.sh" not in text:
        errors.append("triage contract missing completed 003.3 evidence")
    if "- [x] **003.4" not in text or "check_vj_database_ecosystem_docs_contract.py" not in text:
        errors.append("triage contract missing completed 003.4 evidence")
    if "VJLANG-STDLIB-LAYER-003 is complete" not in text:
        errors.append("triage missing LAYER-003 complete note")
    if (
        "vj-language-c-class-followup-2026-07-31.md" not in text
        or "All three are complete" not in text
        or "VJLANG-CWAVE-001`…`003" not in text
    ):
        errors.append("triage missing completed CWAVE pointer")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ stdlib layering: L0-L4 triage published")
    print("VJ stdlib layering: LAYER-001 through LAYER-003 complete")
    print("VJ stdlib layering: DB drivers classified as SPI/ecosystem not stdlib")
    print("VJ stdlib layering: CWAVE follow-up pointer recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
