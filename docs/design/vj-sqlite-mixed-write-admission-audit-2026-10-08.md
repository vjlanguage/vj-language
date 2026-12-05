# SQLite write admission boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The October mixed-write report describes a historical ordinary-product failure;
its calibration, diagnostic, and repair acquisitions are absent from this
checkout. The reported 100 ms timeout is not the current C++ default:
`SqliteStorageConfig::default_busy_timeout_milliseconds` is 5,000 ms, and a
connection installs the configured busy policy when it opens.

Current ownership is split across the [SQLite connection](../../engine/cpp/include/vj/sqlite_connection.hpp),
the [component database service](../../engine/cpp/include/vj/component_database_service.hpp),
and the [worker queue](../../engine/cpp/include/vj/sqlite_worker_queue.hpp).
Admission contention is represented separately from SQL `BUSY`; database
service work is bounded by its worker/connection sizing policy. Focused tests
cover admission retry, timeout/cancellation, connection configuration, and
query/transaction lifecycle in
[`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp)
and [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp).

The old request counts and failure attribution are reported historical results,
not reproduced current behavior. They do not establish current application
correctness or sustained contention performance.
