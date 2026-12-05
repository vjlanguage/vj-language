# Historical SQLite blob `Option` slice

Implemented 2026-08-31. Current wrapper: `stdlib/std/db.vj::getBlobResult`; checked native getter: `src/runtime/vj_native_db.cpp::native_db_get_blob_checked_impl`.

Fixture: `tests/misc/testDbBlobValueOption.vj` asserts byte-preserving non-empty values, empty blobs as `Some(bytes)`, and `None` for SQL NULL, invalid column, and invalid handle. The source wrapper and fixture own the behavior; this record is not a separate acceptance authority.
