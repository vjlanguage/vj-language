# C++ SQLite pool cleanup: production-source integration results

## Status

The pool and task service now use the dedicated cleanup worker in production
source. The current Debug build compiles that integration and its product-runner
consumer. Seven selected native regression tests pass. A separate ThreadSanitizer
build instruments the real connection/pool test, connection implementation and
SQLite amalgamation; its run exits zero with no diagnostics.

The five retained Release products have not been rebuilt or benchmarked for this
source generation. The service still explicitly selects DELETE+FULL. WAL is not
activated, and no new performance result or resolution of the scored AOT p95
failure is claimed. Rust/Cargo remain unchanged.

## Replaced ownership

- `SqlitePool::open` requires the service's cleanup owner and reserves a database
  state before native open. Opening remains reserved until publication or worker
  cleanup; partial/open-publication failure transfers the state to cleanup.
- A SQL worker samples transaction activity before transferring a lease. Lease
  destruction updates slot metadata and requests rollback when needed. It calls
  no SQLite API. A clean normal statement returns its connection directly without
  an extra cleanup queue phase.
- A cleanup worker exclusively selects unleased connections, marks them
  unavailable, and performs rollback/finalization/close outside the state mutex.
  Closing retains the state until all native handles are released. A failed native
  close is retried once; a second failure emits a numeric diagnostic and stops
  the process rather than handing a live handle to a later destructor.
- Source close stops admission while already accepted statements and transaction
  operations drain. Accepted unpublished Begin results cannot publish a new
  transaction after close. Transactions without pending accepted operations are
  retired before ordinary waiting statements proceed.
- Close tasks have a separate bounded budget, so a full ordinary job budget does
  not prevent close admission. Concurrent close callers and repeated close calls
  receive the closed outcome. Close settlement waits for native closure.
- Service shutdown joins SQL work, retires transactions/jobs, drains cleanup and
  inspects retained cleanup errors. The product runner calls shutdown before
  deciding its final exit status.

The mailbox pins internal state, not source wrappers. Dropping the last wrapper
requests cleanup. Source capabilities that outlive service shutdown retain closed
metadata, not a native handle or borrowed cleanup thread.

## Error acknowledgment

The queue retains a bounded first-error/count aggregate for cleanup errors without
an explicit close-task observer. A close-task observer is provisional: successful
settlement acknowledges the native outcome. When the last observer disappears
through shutdown, status-inspection failure or publication failure, the state
either transfers an already closed error to the registry or leaves a future error
for the cleanup worker to report. State locking makes acknowledgment and registry
transfer a single decision. Errors do not disappear when the registry drops its
state pin. Explicitly delivered close errors are not automatically reported again
as unobserved shutdown failures.

The protocol has been reviewed in source. The suite checks mock abandoned-record
error retention, but forced native close-error and pending-close-error shutdown
fixtures remain required before full failure-path acceptance.

## Verified scope

| Evidence | Result |
| --- | --- |
| Selected CTest inventory | Seven tests, zero failures or skips |
| Real pool rollback/close | Uncommitted writes roll back before lease reuse and file reopening; asynchronous close retains live leases |
| Native-open reservation failure | Failed directory open releases its reserved state through cleanup |
| Reservation capacity | 64 real pools admitted; pool 65 rejected before its destination file is created; abandonment retires all reservations |
| Close fence | Accepted waiting queries and transaction queries drain successfully; concurrent/repeated close settles |
| Close admission | Two ordinary job slots are full while close tasks are still admitted |
| Cleanup error aggregate | Simulated failed records retire without losing their numeric error/count |
| ThreadSanitizer | Real connection/pool test plus SQLite instrumented; zero diagnostics, exit zero |

The sanitizer fixture is not the full runtime or task-service sanitizer build.
The selected regression inventory does not establish all language or platform
coverage. Native allocation-failure, forced rollback/close error, delayed real
filesystem cleanup and shutdown-with-pending-close-error gates remain open.

## Reproduction

Use the CMake configuration in the
[storage configuration results](vj-cpp-sqlite-storage-config-component-results-2026-10-04.md).
Build the database resource/task-service, SQLite connection/worker/statement-owner
and cleanup-queue test targets. The exact selected-test command and final JUnit
report are retained in this stage.

For the real pool sanitizer fixture:

```sh
/usr/bin/clang -O1 -g -fsanitize=thread \
  -c src/vendor/sqlite/amalgamation/sqlite3.c \
  -o zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/sqlite_pool_tsan.o
/usr/bin/clang++ -std=c++20 -g -O1 -fsanitize=thread -pthread \
  -I engine/cpp/include -I engine/cpp/src -I src/vendor/sqlite/amalgamation \
  engine/cpp/tests/sqlite_connection_test.cpp engine/cpp/src/sqlite_connection.cpp \
  zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/sqlite_pool_tsan.o \
  -o zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/vj_cpp_sqlite_pool_tsan_test
env TSAN_OPTIONS=halt_on_error=1:exitcode=66 \
  zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/vj_cpp_sqlite_pool_tsan_test
```

Next complete failure fixtures and explicit WAL checkpoint/outcome handling,
then qualify the ordinary product profile, rebuild all five C++ policies and
repeat the equivalent Node.js comparisons. The broader goal remains active.

[Final test command](../plan/evidence/cpp-sqlite-pool-cleanup-integration-2026-10-04/final-test-command.json) (unavailable).
[Final JUnit](../plan/evidence/cpp-sqlite-pool-cleanup-integration-2026-10-04/final-junit.xml) (unavailable).
[Pool sanitizer receipt](../plan/evidence/cpp-sqlite-pool-cleanup-integration-2026-10-04/pool-tsan-command.json) (unavailable).
