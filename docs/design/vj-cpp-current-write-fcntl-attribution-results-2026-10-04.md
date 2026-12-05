# C++ persisted-write fcntl and pre-write gap results

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 syscall-observation report describes three persisted-write cohorts and bounded fcntl captures. Its exact product, syscall archive, and independent replayers are unavailable in this checkout. The observed gaps were boundaries between instrumented calls, not measured journal-open durations or a proven product defect. No performance repair or current cost attribution is established.

Current SQLite work and cleanup ownership are in [`database_task_service.hpp`](../../engine/cpp/include/vj/database_task_service.hpp), [`sqlite_pool.hpp`](../../engine/cpp/include/vj/sqlite_pool.hpp), and [`sqlite_worker_queue.hpp`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp).
