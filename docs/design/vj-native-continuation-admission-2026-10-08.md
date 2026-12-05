# Database continuation admission

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

The bounded continuation preference described as a future candidate in the
October design is implemented in the selected C++ database service. Completion
creates a turn for the resumed owner episode; only a matching direct waiter
may use it. The turn carries no database lease, is time/occupancy bounded, and
expires on cancellation or owner/pool shutdown. `NativeAdmissionFairness`
records the exact ordinary queue head bypassed, so another turn cannot keep
displacing that same head.

| Contract | Owner | Source |
| --- | --- | --- |
| Turn lifetime and bounded work | `NativeAdmissionTurn` | [`native_continuation.hpp`](../../engine/cpp/include/vj/native_continuation.hpp) |
| One-head bypass debt | `NativeAdmissionFairness` | [`native_continuation.hpp`](../../engine/cpp/include/vj/native_continuation.hpp) |
| Completion turn creation and direct-waiter admission | `DatabaseTaskService` | [`database_task_service.hpp`](../../engine/cpp/include/vj/database_task_service.hpp) |
| Pool, writer, and lease admission | `SqlitePool` and worker queue | [`sqlite_pool.hpp`](../../engine/cpp/include/vj/sqlite_pool.hpp), [`sqlite_worker_queue.hpp`](../../engine/cpp/include/vj/sqlite_worker_queue.hpp) |

The original request-associated measurements and single-round performance
decision depended on an acquisition archive that is no longer present. They
are not current performance evidence. Maintained database-service tests cover
pool saturation/retry, writer cleanup, cancellation, and shutdown; no dedicated
test of repeated continuation bypass against the same queue head was found in
the current test sources. The fairness rule is therefore source-verified but
not independently test-verified here.
