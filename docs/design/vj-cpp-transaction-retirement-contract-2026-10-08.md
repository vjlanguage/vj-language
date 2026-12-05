# SQLite transaction retirement boundary

Current source boundary, checked 2026-12-05. A SQLite lease carries a slot
index and generation. Its retirement receipt becomes ready only after cleanup
publishes retirement for that generation; active leases request worker cleanup
when released. The database service retains pending native outcomes and consumes
retirement during its owner-thread drain.

Maintained component fixtures cover transaction and write cancellation, waiting
BEGIN/COMMIT/INSERT, capability collection, busy-wait cancellation, shutdown,
and database recovery. The tests explicitly drain the service after task-scope
cancellation. They establish those component paths, not automatic wakeup for
every production cancellation source, a public scoped cancellation API, all
allocation-failure behavior, or whole-product acceptance.

See [`SqlitePool`](../../engine/cpp/include/vj/sqlite_pool.hpp),
[`ComponentDatabaseService`](../../engine/cpp/include/vj/component_database_service.hpp),
[`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
and [database service fixtures](../../tests/doctest/engine/component_database_service_test.cpp).
The October acquisition timeline and performance observations were generation-
specific; they do not qualify current source or establish a performance effect.
