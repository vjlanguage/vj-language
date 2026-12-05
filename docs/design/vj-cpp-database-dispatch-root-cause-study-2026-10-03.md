# C++ database dispatch boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

DatabaseTaskService owns task admission, connection lease acquisition,
worker submission, completion conversion and task settlement in
[database_task_service.hpp](../../engine/cpp/include/vj/database_task_service.hpp).
SqliteWorkerQueue owns serialized SQLite work and returns the connection lease
with each completion in
[sqlite_worker_queue.hpp](../../engine/cpp/include/vj/sqlite_worker_queue.hpp).
The worker queue and database completion behavior have focused coverage in
[sqlite_worker_queue_test.cpp](../../tests/doctest/engine/sqlite_worker_queue_test.cpp)
and [component_database_service_test.cpp](../../tests/doctest/engine/component_database_service_test.cpp).

The October 2026 five-policy timeline acquisition named by the former study is
absent from this checkout. Its timing tables and attribution cannot be
independently verified here. The separate [database timeline record](vj-cpp-database-task-timeline-2026-10-03.md)
records the same evidence limitation. This file makes no current performance,
causation, or redesign-selection claim.
