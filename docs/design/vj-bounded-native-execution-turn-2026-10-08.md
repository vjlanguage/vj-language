# Bounded native execution and SQLite writer admission

Status: current C++ owner map, rechecked 2026-12-05. The dated ten-round
acceptance is recorded in [the completed mixed-workload report](../completed/vj-cpp-mixed-workload-acceptance-2026-10-09.md).
Its detailed 2026-10-08 raw acquisitions are absent from this checkout, so
reported measurements are not independently reverified here. No result implies
language-wide, platform-wide, installation, release, or general performance
acceptance.

## Current contract

`NativeAdmissionTurn` provides a fixed 10 ms deadline and native-occupancy
budget. `DatabaseTaskService` carries the same turn across eligible standalone
read continuations, while fairness debt ties repeated queue-head displacement
to that exact live turn. Expiry or revocation returns later work to ordinary
scheduling; an admitted native operation is not interrupted.

`SqlitePool::ExecutionIntent` coordinates writer execution with reader
admission under the pool mutex. It is tied to an existing FIFO writer ticket
and, when bound, the exact slot and generation. The intent owns no connection,
statement, or GC root. The journal-mode contract distinguishes rollback modes
from WAL and memory; it does not classify SQL by route or text. Native work is
not replayed or interrupted by intent handling.

`DatabaseTaskService` requests intent before accepting standalone writes and
uses the transaction's retained writer ticket for COMMIT. Read admission,
query preparation, and retained-frame stepping share the pool gate. Readers
already executing can drain; the writer proceeds only when required ownership
is available. Intent retirement precedes FIFO ticket retirement. BEGIN,
ROLLBACK, and in-transaction work preserve their existing ownership rules.

## Owners and focused coverage

- [`NativeAdmissionTurn`](../../engine/cpp/include/vj/native_continuation.hpp) owns the bounded turn and fairness-debt state.
- [`SqlitePool`](../../engine/cpp/include/vj/sqlite_pool.hpp) owns writer tickets,
  journal-mode conflict scope, atomic query admission, and execution intent.
- [`DatabaseTaskService`](../../engine/cpp/include/vj/database_task_service.hpp)
  integrates intent with worker admission and lease retirement.
- [`SqliteWorkerQueue`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp)
  keeps accepted native work and its lease owner through completion.
- [`sqlite_worker_queue_test.cpp`](../../tests/doctest/engine/sqlite_worker_queue_test.cpp)
  covers query parking and resumption with the same lease generation.
- [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp)
  covers service lifecycle and storage-profile behavior.
- [`sqlite_worker_queue_test.cpp` registration](../../build/tests/doctest.zig)
  places the focused test in the Doctest build graph.

The extant source establishes these owner boundaries. No dedicated maintained
unit test for `NativeAdmissionTurn` or its fairness-debt map was found during
this pass. The linked worker and component-service tests establish neighboring
SQLite lifecycle cases, not that turn contract. The missing historical workload
acquisitions are not independently reproduced, and no result qualifies other
workloads or targets.
