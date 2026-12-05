# Historical SQLite `Option<bool>` iteration slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::nextResult`; checked native getter: `src/runtime/vj_native_db.cpp::native_db_next_checked_impl`.

Fixture: `tests/misc/testDbNextOption.vj` covers `Some(true)`, `Some(false)` at EOF, and `None` for invalid or closed handles. The source wrapper and fixture own the behavior; this record is not a separate acceptance authority.
