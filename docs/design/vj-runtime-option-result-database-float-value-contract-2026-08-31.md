# Historical SQLite `Option<float>` slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::getFloatResult`; checked native getter: `src/runtime/vj_native_db.cpp::native_db_get_double_checked_impl`.

Fixture: `tests/misc/testDbFloatValueOption.vj` covers `0.0`, a nonzero REAL, SQL NULL, invalid column, and invalid result handle. The source wrapper and fixture own the behavior; this record is not a separate acceptance authority.
