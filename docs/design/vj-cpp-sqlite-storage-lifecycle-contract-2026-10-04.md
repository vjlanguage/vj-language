# C++ SQLite storage lifecycle

Status: current implementation map, rechecked 2026-12-05. The original
October design's “not implemented” status and five-strategy scope are stale.
This page records the current C++ profile and cleanup owners; it does not claim
power-loss durability or performance acceptance.

## Storage configuration

[`sqlite_storage_policy.hpp`](../../engine/cpp/include/vj/sqlite_storage_policy.hpp)
defines rollback `DELETE`/`FULL`, rollback `PERSIST`/`FULL`, and local-WAL
`WAL`/`FULL` profiles. Private in-memory databases use SQLite's `memory`
journal behavior. [`SqliteConnection::open`](../../engine/cpp/src/sqlite_connection.cpp)
validates the profile and timeout, configures and reads back effective journal,
synchronous, foreign-key, locking, and autocheckpoint settings, and rejects
request SQL that attempts to change those PRAGMAs. The WAL profile is accepted
only for regular local APFS files through the native Unix VFS on Apple Silicon;
it is rejected for memory databases and other targets.

The CLI parses `--sqlite-profile` in the product command owner and passes the
typed profile into the product session and database service. The active CLI
contract is in [`main.cpp`](../../src/main.cpp),
[`cpp_product_options.hpp`](../../engine/cpp/include/vj/cpp_product_options.hpp),
and [`cpp_product_runner.h`](../../engine/cpp/include/vj/cpp_product_runner.h).

## Ownership and retirement

[`SqlitePool`](../../engine/cpp/include/vj/sqlite_pool.hpp) tracks leases,
writer tickets, execution intent, and closing state. It does not perform
blocking SQLite cleanup from a lease destructor. [`SqliteCleanupQueue`](../../engine/cpp/include/vj/sqlite_cleanup_queue.hpp)
retains cleanup records and runs rollback, WAL passive checkpoint, and native
close on its worker. It keeps per-connection cleanup outcomes; after a native
close failure it retries once and terminates if the handle still cannot be
released. Checkpoint contention can leave a valid WAL pending; an operational
checkpoint error is retained while close is attempted.
[`ComponentDatabaseService`](../../engine/cpp/include/vj/component_database_service.hpp)
owns admission, task completion, explicit close, and shutdown integration.

## Focused tests

- [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp)
  covers effective storage profiles, admission, cancellation, duplicate close,
  and shutdown.
- [`sqlite_cleanup_queue_test.cpp`](../../tests/doctest/engine/sqlite_cleanup_queue_test.cpp)
  covers cleanup queue reservation, retirement, and error delivery.
- [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp)
  covers lease and transaction ownership across worker operations.
- [`sqlite_connection_test.cpp`](../../engine/cpp/tests/sqlite_connection_test.cpp)
  contains native connection/checkpoint fault fixtures, but no maintained
  invocation was located during this review.

The checked-in tests establish these focused behaviors, not a power-loss
certification, every filesystem's durability contract, cross-platform WAL
support, or a comparative workload result. The 2026-10-04 acquisition paths in
the original design are absent from this checkout; their performance and
strategy qualification claims are not repeated here.
