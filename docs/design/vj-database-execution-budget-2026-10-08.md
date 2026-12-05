# Database execution budget

<!-- VJ-DOC-SCOPE: current owner map with historical experiment note; acquisition snapshots are unavailable -->

## Current construction

[`ComponentDatabaseService`](../../engine/cpp/include/vj/component_database_service.hpp) derives its worker count from `bounded_http_worker_count(SqliteWorkerQueue::maximum_worker_count)`. That helper bounds workers by the available native CPU count and, when set, `VJ_HTTP_EXECUTION_WORKERS`. File-backed SQLite pools receive `max(2, worker_count)` connections; private in-memory pools receive one connection. The service is bound by [`ComponentHostExecutor`](../../engine/cpp/include/vj/component_host_executor.hpp).

The executor width and connection count are distinct quantities. SQLite writer admission and connection leases are owned by [`NativeDatabaseOperations`](../../engine/cpp/include/vj/native_database_operations.hpp) and the SQLite pool. Relevant source fixtures are [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp), [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp), and [`database_resource_test.cpp`](../../tests/doctest/engine/database_resource_test.cpp). The worker-sizing policy itself has no focused test found in the registered doctest source list.

## Historical experiment

The October 2026 record compared fixed and CPU-derived worker/connection budgets and reported a failed four-worker/four-connection mixed workload. Its cited acquisition files are absent from this checkout. The previously recorded two-worker/two-connection construction is no longer current, and the report's performance, fault-replay, and acquisition pass claims are not independently verified. No performance acceptance is claimed here.
