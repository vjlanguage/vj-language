# C++ database task observation

Current diagnostic owners are [`DatabaseTaskTimeline`](../../engine/cpp/include/vj/database_task_timeline.hpp),
[`DatabaseTaskService`](../../engine/cpp/include/vj/database_task_service.hpp),
and [`SqliteWorkerQueue`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp).
The typed observer records numeric task, lease, worker, result, and settlement
observations; the window collector provides bounded aggregate output.

Maintained fixtures cover bounded window collection and worker timing handoff:
[`database_task_window_collector_test.cpp`](../../tests/doctest/engine/database_task_window_collector_test.cpp)
and [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp).
The October report's standalone and five-policy evidence directories are absent
from this checkout. No enabled-observer application acquisition is retained, so
the observer does not explain the historical p95 failures or establish a current
performance result.
