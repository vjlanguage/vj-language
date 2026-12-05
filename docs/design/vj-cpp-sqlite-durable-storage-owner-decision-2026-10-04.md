# SQLite storage profile decision record

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical reference.

The October 2026 candidate decision preceded the current typed SQLite profile and
cleanup owners. Current profiles, effective-setting checks, platform admission,
worker cleanup, and focused test boundaries are recorded in the
[SQLite storage lifecycle contract](vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md)
and implemented by [`sqlite_storage_policy.hpp`](../../engine/cpp/include/vj/sqlite_storage_policy.hpp),
[`sqlite_connection.cpp`](../../engine/cpp/src/sqlite_connection.cpp), and
[`component_database_service.hpp`](../../engine/cpp/include/vj/component_database_service.hpp).

The linked October write/replay pages retain their own dated workload results.
Those results do not qualify the current profiles or establish a current
performance comparison.
