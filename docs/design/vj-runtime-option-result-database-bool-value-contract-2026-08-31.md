# Historical SQLite `Option<bool>` slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::getBoolResult`; checked native getter: `src/runtime/vj_native_db.cpp::native_db_get_bool_checked_impl`.

Fixture: `tests/misc/testDbBoolValueOption.vj` covers false, true, SQL NULL, invalid column, and invalid result handle. The source wrapper and fixture own the behavior; this record is not a separate acceptance authority.
