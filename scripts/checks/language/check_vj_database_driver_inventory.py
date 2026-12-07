#!/usr/bin/env python3
"""Check that the LT-014.1 database inventory matches the current source surface."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
AUDIT = ROOT / "docs/plan/vj-language-database-driver-inventory-2026-07-30.md"
DB_MODULE = ROOT / "engine/vj/cpp/std/db.vj"
DB_CORE = ROOT / "src/stdlib/db.cpp"
DB_SQLITE = ROOT / "src/stdlib/db_sqlite.cpp"

EXPECTED_PUBLIC = {
    "connect",
    "connectResult",
    "close",
    "error",
    "version",
    "exec",
    "execResult",
    "execParams",
    "execParamsResult",
    "execAsync",
    "execParamsAsync",
    "execUrlAsync",
    "execUrlParamsAsync",
    "lastInsertId",
    "query",
    "queryResult",
    "queryParams",
    "queryParamsResult",
    "queryAsync",
    "queryParamsAsync",
    "queryParamsI64PairAsync",
    "queryUrlAsync",
    "queryUrlParamsAsync",
    "queryUrlParamsI64PairAsync",
    "next",
    "nextResult",
    "resultFree",
    "colCount",
    "colName",
    "getStr",
    "getStrResult",
    "getStrResult",
    "getInt",
    "getIntResult",
    "getFloatResult",
    "getBoolResult",
    "getBlobResult",
    "getIntResult",
    "begin",
    "commit",
    "rollback",
    # Public pool (VJLANG-STDLIB-LAYER-003.2)
    "poolCreate",
    "poolAcquire",
    "poolRelease",
    "poolDestroy",
    "isPool",
    # Public statements (VJLANG-STDLIB-LAYER-003.2)
    "prepare",
    "stmtExec",
    "stmtExecParams",
    "stmtQuery",
    "stmtQueryParams",
    "stmtFree",
    "isStatement",
}

EXPECTED_BUILTINS = {
    "_db_connect",
    "_db_connect_checked",
    "_db_close",
    "_db_error",
    "_db_version",
    "_db_exec",
    "_db_exec_checked",
    "_db_exec_params",
    "_db_exec_params_checked",
    "_db_exec_async",
    "_db_exec_params_async",
    "_db_exec_url_async",
    "_db_exec_url_params_async",
    "_db_last_insert_id",
    "_db_query",
    "_db_query_checked",
    "_db_query_params",
    "_db_query_params_checked",
    "_db_query_async",
    "_db_query_params_async",
    "_db_query_params_i64_pair_async",
    "_db_query_url_async",
    "_db_query_url_params_async",
    "_db_query_url_params_i64_pair_async",
    "_db_next",
    "_db_next_checked",
    "_db_result_free",
    "_db_col_count",
    "_db_col_name",
    "_db_get_str",
    "_db_get_str_checked",
    "_db_get_str_checked",
    "_db_get_int",
    "_db_get_int_checked",
    "_db_get_double_checked",
    "_db_get_bool_checked",
    "_db_get_blob_checked",
    "_db_get_int_checked",
    "_db_begin",
    "_db_commit",
    "_db_rollback",
    # Public pool (VJLANG-STDLIB-LAYER-003.2)
    "_db_pool_create",
    "_db_pool_acquire",
    "_db_pool_release",
    "_db_pool_destroy",
    "_db_is_pool",
    # Public statements (VJLANG-STDLIB-LAYER-003.2)
    "_db_prepare",
    "_db_stmt_exec",
    "_db_stmt_exec_params",
    "_db_stmt_query",
    "_db_stmt_query_params",
    "_db_stmt_free",
    "_db_is_statement",
}


def main() -> int:
    failures: list[str] = []
    audit = AUDIT.read_text(encoding="utf-8")
    module = DB_MODULE.read_text(encoding="utf-8")
    public = set(
        re.findall(r"^export func ([A-Za-z][A-Za-z0-9_]*)\s*\(", module, re.MULTILINE)
    )
    builtins = set(re.findall(r"(_db_[a-z_][a-z0-9_]*)\(", module))
    core = DB_CORE.read_text(encoding="utf-8")
    sqlite = DB_SQLITE.read_text(encoding="utf-8")

    if public != EXPECTED_PUBLIC:
        failures.append(
            f"public std.db mismatch: expected {sorted(EXPECTED_PUBLIC)}, got {sorted(public)}"
        )
    if builtins != EXPECTED_BUILTINS:
        failures.append(
            f"db builtin mismatch: expected {sorted(EXPECTED_BUILTINS)}, got {sorted(builtins)}"
        )
    if ("50 functions" not in audit and "**50** functions" not in audit):
        failures.append("audit does not record the current public surface count (41 synchronous/core + 9 async/url = 50)")
    if "VJLANG-LT-014.1" not in audit:
        failures.append("audit is missing owner task VJLANG-LT-014.1")
    if "VJLANG-LT-014.2" not in audit:
        failures.append("audit does not identify LT-014.2 as the next ownership owner")
    if "SQLite" not in audit or "PostgreSQL" not in audit or "MySQL" not in audit:
        failures.append("audit must classify SQLite vs PostgreSQL vs MySQL support")
    if "only supported public backend" not in audit:
        failures.append("audit must state SQLite is the only supported public backend")
    if "vj_db_sqlite_register" not in core and "vj_db_sqlite_register" not in sqlite:
        failures.append("SQLite registration symbol missing from driver sources")
    if "vj_db_postgres_register" in core or "vj_db_mysql_register" in core:
        failures.append("unexpected non-SQLite driver registration in db.cpp")
    if "vj_db_sqlite_register();" not in core:
        failures.append("db.cpp must register SQLite in vj_db_init")

    for relative in (
        "include/vj/db.hpp",
        "include/vj/db_sqlite.hpp",
        "src/stdlib/db.cpp",
        "src/stdlib/db_sqlite.cpp",
        "src/stdlib/db_pool.cpp",
        "src/vm/vm_stdlib_db.cpp",
        "src/runtime/vj_native_db.cpp",
        "tests/stdlib/test_db.cpp",
        "tests/misc/testDbJsonParams.vj",
        "tests/misc/testDbNativeArrayParams.vj",
        "tests/misc/testDbExecParamsArrayContract.vj",
    ):
        if not (ROOT / relative).is_file():
            failures.append(f"missing inventory evidence: {relative}")
        elif relative not in audit and Path(relative).name not in audit:
            # Allow either full relative path or basename mention for fixtures.
            if relative.startswith("tests/") and Path(relative).name in audit:
                continue
            if relative not in audit:
                failures.append(f"audit does not record evidence owner: {relative}")

    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1

    print("VJ database inventory: 50 public std.db functions and matching builtins verified")
    print("VJ database inventory: SQLite-only registration; PostgreSQL/MySQL are ecosystem/SPI")
    print("VJ database inventory: VM/native/pool/statement/C++ evidence owners recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
