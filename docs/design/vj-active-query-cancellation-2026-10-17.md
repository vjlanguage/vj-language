# Cooperative cancellation of native database execution

Status: implemented; stable final Fast/Safe product/database and three ordinary service lanes pass. Complete lifecycle qualification remains open.

## Baseline and owning defect

NativeDatabaseOperations::cancel only marks a job and suppresses publication.
SqliteWorkerQueue never receives that state. A long running sqlite3_step therefore
continues until completion; NativeWorkerQueue::stop joins that work. Parked-read
cancellation and a cancelled managed Task do not prove physical execution stops.
Use a finite million-row recursive query and a public SQLite extension execution
barrier to prove entry before cancellation and count actual subsequent work. This
is a correctness fixture, not a performance workload or product execution selector.

## Comparison and selected boundary

SQLite documents [progress callbacks](https://www.sqlite.org/c3ref/progress_handler.html)
for prepare/step VM work and [cross-thread interruption](https://www.sqlite.org/c3ref/interrupt.html).
Cross-thread interruption requires native-handle lifetime synchronization and is
ineffective before any statement starts. A connection-scoped progress callback
reading one detached operation token covers cancellation before or during execution
without exposing a native handle to the scheduler. Choose that boundary.

Each native Job and detached Request share an atomic cancellation flag. The owner
sets it on cancel and sets all outstanding flags before joining workers at shutdown.
The worker rejects already cancelled work before execution. During a lease-owned
worker turn, a scoped connection callback polls the flag every 1000 VM instructions.
The callback does no allocation, managed access, SQLite modification or locking.
This interval is a cooperative check granularity, not a latency guarantee.

## Invariants, concurrency and lifetimes

- Only the execution owner changes Job state; only the atomic flag crosses threads.
- The Job and Request retain the token until completion/retirement. The worker scope
  removes its callback before publishing a lease handoff or allowing reuse/cleanup.
- The callback is installed/removed under the connection mutex; lease exclusivity
  provides one SQL owner. It never survives the worker turn, parked handoff, writer
  reclassification or exception unwinding. Direct synchronous calls retain defaults.
- The callback is a native implementation detail. No public language operation,
  tier, scheduler, package/artifact format, fallback or GC root changes.
- Cancelled results remain suppressed until physical completion and existing cleanup
  acknowledgements. SQLite interruptions may roll back explicit writes; cancellation
  does not promise undo of an operation already committed.
- Transaction retirement, writer intent, queued work, read-as-write admission and
  recovery retain their existing owner boundaries. Cleanup rollback runs without a
  cancelled callback. Cancel is monotonic; later lease reuse gets a different token.
- Open/pool initialization and blocking native extensions are outside SQLite VM
  callback coverage. Existing finite busy waits remain bounded by storage policy;
  this change does not claim immediate cancellation during a native busy callback.
- Allocation failure before accepted admission exposes no partial task/output. No
  fallback silently continues a cancelled SQL operation on another execution owner.

## Migration and acceptance

Retain the active-query regression failure against the old owner. Add detached token
ownership, worker precheck, scoped callback and shutdown requests, then verify the
regression stops before all rows execute and the same database recovers. Preserve
existing OOM, query/nullable/error/write/transaction/storage-profile/root gates.
Run guarded Fast/Safe product/database checks and ordinary source/program/AOT service
checks with new producer identities. Add deterministic shutdown qualification where
physical entry and stop ordering can be proven; do not infer it from cancel alone.

Core placement supports responsive backend services and automation and gives agents
a verifiable cancellation boundary. Cost is one token allocation per asynchronous
operation and one atomic read per progress callback; performance impact is unknown.
The original historical HTTP reset failure remains unattributed and registered.
No new Node comparison or completion percentage is permitted.

## First red/green acquisition

The corrected execution-barrier fixture fails on the old owner after exactly
1,000,000 native function calls. With the detached token and callback scope it
passes with 52 calls in the first run, and the same database accepts SELECT 42
and closes. These counts establish physical work interruption in this fixture;
they are not performance ratios or a guaranteed instruction/latency bound.
Two preliminary fixture errors (API spelling and managed cancellation before
owner drain) are retained separately and do not count as the defect reproduction.

Final scoped verification includes the exact recovered Integer value42. Stable
Fast/Safe each stop at 52 callbacks in this fixture; ordinary services validate
240 responses. Read-only C++ review finds no scoped blockers. The initial
acquisition left active writes and shutdown after physical entry unproven; the
separate [shutdown qualification](vj-active-shutdown-qualification-2026-10-17.md)
now covers transactional query and write shutdown after physical entry. Full
service lifecycle and workload acceptance remain open.
