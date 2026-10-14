#!/usr/bin/env python3
"""Fail-closed gate for STDLIB-LAYER-003.1..003.3 database Driver SPI contract."""

from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-database-driver-spi-contract-2026-07-31.md"
DB_H = ROOT / "include/vj/db.hpp"
DB_CPP = ROOT / "src/stdlib/db.cpp"
SQLITE_CPP = ROOT / "src/stdlib/db_sqlite.cpp"
SQLITE_H = ROOT / "include/vj/db_sqlite.hpp"
SPI_FIXTURE = ROOT / "tests/stdlib/test_db_spi_fixture.cpp"
SPI_FIXTURE_SCRIPT = ROOT / "scripts/checks/language/check_vj_database_spi_fixture.sh"
TRIAGE = ROOT / "docs/plan/vj-language-stdlib-layering-deferred-triage-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print(f"ERROR: missing {CONTRACT}")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-STDLIB-LAYER-003.1",
        "VjDbDriver",
        "vj_db_register_driver",
        "Required registration fields",
        "connect",
        "close",
        "prepare",
        "bind_null",
        "bind_int",
        "execute",
        "query",
        "result_free",
        "next",
        "begin",
        "commit",
        "rollback",
        "error_code",
        "URL scheme",
        "fail closed",
        "must not implicitly `commit`",
        "Resource and GC rules",
        "Out-of-tree driver obligations",
        "SQLite remains the only type registered",
        "PostgreSQL/MySQL",
        "VJLANG-LT-014.2",
        "VJLANG-STDLIB-LAYER-003.2",
        "VJLANG-STDLIB-LAYER-003.3",
        "check_vj_database_driver_spi_contract.py",
        "Rejected alternatives",
        "Silent fallback",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"SPI contract missing: {phrase}")

    db_h = DB_H.read_text(encoding="utf-8")
    for phrase in (
        "struct VjDbDriver {",
        "vj_db_register_driver",
        "(*connect)",
        "(*prepare)",
        "(*bind_int)",
        "(*execute)",
        "(*query)",
        "(*result_free)",
        "(*next)",
        "(*begin)",
        "(*commit)",
        "(*rollback)",
        "(*close)",
    ):
        if phrase not in db_h:
            errors.append(f"db.hpp missing SPI anchor: {phrase}")

    db_cpp = DB_CPP.read_text(encoding="utf-8")
    if "vj_db_sqlite_register" not in db_cpp:
        errors.append("db.cpp must register SQLite via vj_db_sqlite_register")
    if "vj_db_postgres_register" in db_cpp or "vj_db_mysql_register" in db_cpp:
        errors.append("db.cpp must not register PostgreSQL/MySQL drivers in-tree")

    sqlite = SQLITE_CPP.read_text(encoding="utf-8")
    if "vj_db_sqlite_register" not in sqlite:
        errors.append("db_sqlite.cpp missing vj_db_sqlite_register")
    if "VjDbDriver" not in sqlite and "g_sqlite_driver" not in sqlite:
        errors.append("db_sqlite.cpp missing SQLite VjDbDriver vtable")

    # 003.3: connection-header dispatch
    if "VjDbDriver* driver" not in db_h:
        errors.append("db.h missing VjDbConnection.driver header field")

    for header_phrase in ("VjDbConnection", "VjDbStatement", "VjDbResult"):
        if f"struct {header_phrase} {{" not in db_h:
            errors.append(f"db.hpp missing concrete definition for {header_phrase}")

    if SQLITE_H.is_file():
        sqlite_h = SQLITE_H.read_text(encoding="utf-8")
        if "VjDbDriver* driver" not in sqlite_h:
            errors.append("db_sqlite.h missing VjDbSqliteConnection.driver field")
    else:
        errors.append("missing include/vj/db_sqlite.hpp")

    # 003.3: fictional SPI fixture
    if not SPI_FIXTURE.is_file():
        errors.append("missing tests/stdlib/test_db_spi_fixture.cpp")
    else:
        fixture_text = SPI_FIXTURE.read_text(encoding="utf-8")
        for phrase in ("fictional", "vj_db_register_driver", "vj_db_connect"):
            if phrase not in fixture_text:
                errors.append(f"SPI fixture missing: {phrase}")

    if not SPI_FIXTURE_SCRIPT.is_file():
        errors.append("missing scripts/checks/language/check_vj_database_spi_fixture.sh")

    # 003.3: contract doc evidence anchors
    for phrase in (
        "connection-header dispatch",
        "Fictional out-of-tree SPI fixture",
        "test_db_spi_fixture.cpp",
        "check_vj_database_spi_fixture.sh",
    ):
        if phrase not in text:
            errors.append(f"SPI contract doc missing 003.3 evidence: {phrase}")

    if TRIAGE.is_file():
        triage = TRIAGE.read_text(encoding="utf-8")
        if "vj-language-database-driver-spi-contract-2026-07-31.md" not in triage:
            errors.append("triage missing SPI contract evidence path")
        if "check_vj_database_driver_spi_contract.py" not in triage:
            errors.append("triage missing SPI contract checker evidence")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ database Driver SPI: register/connect/bind/query/close rules recorded")
    print("VJ database Driver SPI: SQLite L3 reference; PG/MySQL remain ecosystem")
    print("VJ database Driver SPI: resource/GC and fail-closed URL selection locked")
    print("VJ database Driver SPI: 003.3 connection-header dispatch + SPI fixture verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
