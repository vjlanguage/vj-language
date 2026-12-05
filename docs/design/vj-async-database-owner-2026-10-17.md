# Asynchronous database owner

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

Task-returning database operations detach inputs and submit native work through
`NativeDatabaseOperations` and `SqliteWorkerQueue`; managed Task results are
published by the owner-thread drain. `DbQuerySync` is a separate synchronous
read-only effect and does not create a Task or suspend a frame. There is no
request-count-selected inline asynchronous read path.

| Boundary | Owner | Source and tests |
| --- | --- | --- |
| Checked host submission and pending result ownership | `ComponentDatabaseService` | [`component_database_service.hpp`](../../engine/cpp/include/vj/component_database_service.hpp); `asynchronous_read_admission`, `allocation_failure` in [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp) |
| Worker execution, retry, and native cancellation | `NativeDatabaseOperations`, `DatabaseTaskService`, `SqliteWorkerQueue` | [`database_task_service.hpp`](../../engine/cpp/include/vj/database_task_service.hpp), [`sqlite_worker_queue.hpp`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp); `busy_wait_cancellation_and_shutdown`, `active_query_cancellation`, `active_database_shutdown` |
| Synchronous read contract | `ComponentDatabaseService::query_sync` | [`component_database_service.hpp`](../../engine/cpp/include/vj/component_database_service.hpp); `synchronous_query_is_rejected_after_close_admission` |
| Managed roots and cleanup | task store, completion drain, lease retirement | `cancellation_and_roots`, `writer_cleanup_releases_admission_retry` in [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp) |

These owners and probes establish the database boundary only. Full HTTP/Blog
equivalence and workload performance are separate acceptance questions; the
old inline-read measurements and rollout checklist are not current guidance.
