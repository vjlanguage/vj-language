#!/usr/bin/env python3
"""Fail-closed gate for STDLIB-LAYER-003.4 PG/MySQL ecosystem docs sync."""

from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
DB_H = ROOT / "include/vj/db.hpp"
INVENTORY = ROOT / "docs/plan/vj-language-database-driver-inventory-2026-07-30.md"
DEFERRED = ROOT / "docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md"
TRIAGE = ROOT / "docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md"
LANG_REF = ROOT / "docs/reference/language-reference.md"
DB_VJ = ROOT / "engine/vj/cpp/std/db.vj"


def main() -> int:
    errors: list[str] = []

    db_h = DB_H.read_text(encoding="utf-8")
    for phrase in (
        "In-tree L3 reference backend: SQLite only",
        "ecosystem / L4 drivers",
        "not language TODOs",
        "Reserved URL prefixes for ecosystem SPI drivers",
    ):
        if phrase not in db_h:
            errors.append(f"db.h missing ecosystem wording: {phrase}")
    if "supporting:\n * - Multiple database backends (SQLite, PostgreSQL, MySQL)" in db_h:
        errors.append("db.h still claims multi-backend product support")

    inventory = INVENTORY.read_text(encoding="utf-8")
    for phrase in (
        "ecosystem / L4",
        "not language stdlib TODOs",
        "Driver SPI",
        "fail closed until an out-of-tree driver registers",
    ):
        if phrase not in inventory:
            errors.append(f"inventory missing: {phrase}")
    if "PostgreSQL/MySQL remain unimplemented; docs must not" in inventory:
        errors.append("inventory still frames PG/MySQL as unfinished language work")

    deferred = DEFERRED.read_text(encoding="utf-8")
    for phrase in (
        "Not language TODOs",
        "L4 ecosystem",
        "VJLANG-STDLIB-LAYER-003` complete",
        "implement only as packages/FFI",
    ):
        if phrase not in deferred:
            errors.append(f"deferred matrix missing: {phrase}")

    triage = TRIAGE.read_text(encoding="utf-8")
    if "- [x] **003.4" not in triage:
        errors.append("triage missing completed 003.4 checkbox")
    if "VJLANG-STDLIB-LAYER-003 is complete" not in triage:
        errors.append("triage missing LAYER-003 complete note")
    if "check_vj_database_ecosystem_docs_contract.py" not in triage:
        errors.append("triage missing 003.4 checker evidence")

    lang_ref = LANG_REF.read_text(encoding="utf-8")
    if "ecosystem Driver SPI" not in lang_ref and "ecosystem" not in lang_ref:
        errors.append("language-reference missing ecosystem SPI wording for std.db")
    if "SQLite in-tree" not in lang_ref:
        errors.append("language-reference missing SQLite in-tree wording")

    db_vj = DB_VJ.read_text(encoding="utf-8")
    if "ecosystem Driver SPI" not in db_vj:
        errors.append("std.db.vj missing ecosystem Driver SPI module comment")
    if "not language TODOs" not in db_vj:
        errors.append("std.db.vj missing not-language-TODOs wording")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ database ecosystem docs: PG/MySQL classified as L4 behind SPI")
    print("VJ database ecosystem docs: db.h/inventory/matrix/std.db no longer language TODOs")
    print("VJ database ecosystem docs: LAYER-003.4 evidence locked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
