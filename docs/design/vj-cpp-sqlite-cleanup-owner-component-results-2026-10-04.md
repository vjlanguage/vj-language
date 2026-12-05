# C++ SQLite cleanup owner: queue component results

## Current boundary

The dedicated cleanup queue is implemented and qualified as a component. It is
not yet connected to `SqlitePool` or `DatabaseTaskService`. Their existing lease
destruction and `begin_close` paths still perform SQLite cleanup on the calling
thread. No production latency improvement or WAL integration is claimed here.
Rust and Cargo are not modified.

This component supplies the bounded worker/mailbox owner required by the
[reviewed lifecycle contract](vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md).
The next implementation step replaces the production pool/state cleanup paths;
the queue is not an alternate product selector or a benchmark execution path.

## Ownership and behavior

`SqliteCleanupQueue` owns one cleanup thread. Capabilities can retain a mailbox
reservation after the thread owner is destroyed; they do not retain a borrowed
HostLoop pointer or a thread object. Worker notification is joined before its
borrowed callback is cleared.

The mailbox pins internal database-state records, not source capability wrappers.
It has 64 fixed slots. Reserve a slot before native open, and retain it through
opening, unpublished state, draining and finalization until worker retirement.
The slot's intrusive ready links and repeated-phase flag require no per-request
allocation. Requests during a running phase coalesce into one later phase. A
retirement acknowledgment releases the reservation; a retained phase leaves it
occupied even when no phase is queued. Slot generations reject stale tokens
after reuse. Duplicate registration of the same live record is rejected.

The pre-open owner may cancel a reservation only before any cleanup request. It
must have no native handle. Dropping a token never releases native state. Queue
shutdown stops new reservations, requests shutdown for every retained record,
and joins only after their retirement. A leased state can remain reserved while
shutdown waits; its lease owner must acknowledge release and request the next
phase. Record destruction occurs outside the mailbox lock.

Database-state implementations must make `request_shutdown` thread safe and
idempotent, including calls racing a completed cleanup phase. It must perform no
SQLite calls, allocation or blocking wait. `perform_cleanup` executes only on
the cleanup worker. `Retired` certifies that no native handle or cleanup
obligation remains. The pool/service integration must enforce this certification;
the queue cannot infer it from an arbitrary record implementation.

## Verified component results

The new test covers:

- All 64 reserved slots, rejection of slot 65 and duplicate registration,
  unopened cancellation, slot reuse and stale-token rejection.
- Shutdown of all reserved records on the cleanup worker, with no intercepted
  C++ allocation during that shutdown.
- 1,000 duplicate requests while a phase is blocked, coalesced into one later
  phase, with no intercepted C++ allocation during submission.
- Retained ownership between phases and rejection of cancellation after a
  cleanup request.
- A token outliving the queue thread, without keeping retired state alive or
  accessing a destroyed notification target.
- Shutdown waiting for a simulated lease acknowledgment without releasing its
  reservation early.
- 100 concurrent request/cancel/shutdown races per executable run.

CTest repeated the cleanup test 20 times successfully (2,000 race rounds).
Its repeat JUnit file records one test case; the retained command output proves
the 20 runs. A separate Apple Clang ThreadSanitizer build and run of this
component exited zero with no diagnostics. Seven selected native regression
tests passed with zero failures or skips, including the six previously qualified
storage/database tests.

The allocation checks intercept C++ `operator new`; they do not measure every
native or operating-system allocation. ThreadSanitizer coverage is restricted
to this queue component and its simulated records. It does not qualify the full
product runtime or prove race freedom for the pending database integration.

## Reproduction

Configure the existing component build with the command in the
[storage configuration results](vj-cpp-sqlite-storage-config-component-results-2026-10-04.md),
then run:

```sh
cmake --build zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  --parallel 2 --target vj_cpp_sqlite_cleanup_queue_test
ctest --test-dir zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  --output-on-failure --no-tests=error -R '^cpp-sqlite-cleanup-queue$' \
  --repeat until-fail:20
/usr/bin/clang++ -std=c++20 -g -O1 -fsanitize=thread -pthread \
  -I engine/cpp/include engine/cpp/tests/sqlite_cleanup_queue_test.cpp \
  -o zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/vj_cpp_sqlite_cleanup_queue_tsan_test
env TSAN_OPTIONS=halt_on_error=1:exitcode=66 \
  zig-out/qualification/cpp-sqlite-storage-config-2026-10-04/vj_cpp_sqlite_cleanup_queue_tsan_test
```

## Required integration gates

Implement database-state records and connect reservation admission, worker
rollback/checkpoint/close, abandonment, accepted-job close fences and transaction
draining. Reserve cleanup before native open and preserve that owner through
publication failure. Validate delayed real SQLite close, task queue saturation,
shutdown with outstanding jobs and capabilities, and failed-close handling.
Then complete WAL recovery/profile qualification, rebuild the five C++ products
and run equivalent Node.js comparisons. The prior scored AOT latency failure
remains unresolved.

[Repeated-run receipt](../plan/evidence/cpp-sqlite-cleanup-owner-component-2026-10-04/repeated-component-command.json) (unavailable).
[ThreadSanitizer run receipt](../plan/evidence/cpp-sqlite-cleanup-owner-component-2026-10-04/final-tsan-command.json) (unavailable).
[Selected regression JUnit](../plan/evidence/cpp-sqlite-cleanup-owner-component-2026-10-04/final-regression-junit.xml) (unavailable).
