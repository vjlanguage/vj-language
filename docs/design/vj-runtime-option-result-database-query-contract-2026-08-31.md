# Historical SQLite query `Result` slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::queryResult`; checked native owner: `src/runtime/vj_native_db.cpp::native_db_query_checked_impl`.

Fixture: `tests/misc/testDbQueryResult.vj` asserts successful result ownership/release and structured errors for malformed SQL and invalid connection. The source wrapper and fixture own the behavior; no CI invocation or passing-run claim is made here.
