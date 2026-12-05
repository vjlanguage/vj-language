# Historical SQLite column-name `Option` slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::colName`; raw getter: `src/runtime/vj_native_db.cpp::native_db_col_name_impl`.

Fixture: `tests/misc/testDbColumnNameOption.vj` asserts a real column name and `None` for an out-of-range index. The source wrapper and fixture own the behavior; this record is not a separate acceptance authority.
