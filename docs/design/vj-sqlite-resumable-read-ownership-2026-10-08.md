# SQLite resumable read ownership

A standalone SQLite query that encounters eligible `SQLITE_BUSY` at step can park and resume its existing request while retaining the connection lease, statement, parameters, and accumulated rows. The lease slot records whether the read is polling, parked without its shared lock, or awaiting native cleanup. Writer execution waits for active reads and for exceptional read cleanup; ordinary reader computation does not hold an exclusive pool-wide permit.

`SqliteWorkerQueue::Perform` owns query preparation and polling. `NativeDatabaseOperations` retains the request across parked retries and accounts parked time against the configured busy budget. `DatabaseTaskService` schedules one-millisecond retry opportunities on the owner loop. `SqlitePool` owns lease generations, writer admission, read handoff, and cleanup retirement. CPU affinity and the optional `VJ_HTTP_EXECUTION_WORKERS` setting determine worker counts; component database connections are at least two and otherwise track that bounded worker count.

Current implementation owners:

- [`sqlite_pool.hpp`](../../engine/cpp/include/vj/sqlite_pool.hpp)
- [`sqlite_worker_queue.hpp`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp)
- [`native_database_operations.hpp`](../../engine/cpp/include/vj/native_database_operations.hpp)
- [`database_task_service.hpp`](../../engine/cpp/include/vj/database_task_service.hpp)
- [`component_database_service.hpp`](../../engine/cpp/include/vj/component_database_service.hpp) and [`native_worker_sizing.hpp`](../../engine/cpp/include/vj/native_worker_sizing.hpp)

Focused probes cover queue parking/resume, pool admission and writer/read handoff, service timeout/cancellation/recovery, and product-level cancellation during lock waits in [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp), [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp), and [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp). These tests establish the exercised ownership behavior, not a workload performance qualification.

The October 2026 mixed-workload cohorts and timing claims formerly recorded here depend on acquisition directories absent from this checkout. They are not independently verifiable from the retained material and are not current performance evidence.
