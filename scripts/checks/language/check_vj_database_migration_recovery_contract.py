#!/usr/bin/env python3
"""Check the bounded LT-014.4 database migration/recovery contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-database-migration-recovery-contract-2026-07-30.md"
SQLITE_HEADER = ROOT / "include/vj/db_sqlite.hpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    header = SQLITE_HEADER.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-014.4",
        "migrate(conn, migrations)",
        "migrateTo(conn, migrations, version)",
        "schemaVersion(conn)",
        "vacuum(conn)",
        "backup(conn, destPath)",
        "vj_schema_migrations",
        "upSql",
        "downSql",
        "no-op success",
        "rollback(conn)",
        "never shell out",
        "sqlite3",
        "auto-run migrations",
        "vj_db_sqlite_vacuum",
        "vj_db_sqlite_backup",
        "VJLANG-LT-014.2",
        "VJLANG-LT-014.5",
        "VJLANG-LT-043",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: database migration/recovery contract is missing: {phrase}")
        return 1

    if "vj_db_sqlite_vacuum" not in header or "vj_db_sqlite_backup" not in header:
        print("ERROR: SQLite header no longer exposes vacuum/backup baselines")
        return 1
    if "| `migrate(conn, migrations)` |" not in text:
        print("ERROR: public entry-point table is incomplete")
        return 1

    print("VJ database recovery: migrate/schemaVersion/vacuum/backup entry points recorded")
    print("VJ database recovery: fail-closed rollback and no shell-out rules recorded")
    print("VJ database recovery: C vacuum/backup baseline retained until std.db exports land")
    return 0


if __name__ == "__main__":
    sys.exit(main())
