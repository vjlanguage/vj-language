# Blog reference asynchronous database owner

Status: implementation contract, recorded before replacement. This change targets the ordinary Node Blog reference application's database boundary. It does not establish full VJ/Node application equivalence or performance acceptance.

## Baseline and cause

The reference server selects synchronous main-thread SQLite or synchronous worker-thread SQLite with an environment selector. Authentication always uses a separate synchronous connection. The worker queue has no request cancellation interface: an event-loop abort message cannot run while DatabaseSync executes SQL. Terminating a worker is not evidence of native interruption or transaction rollback. An actual startup attempt is retained in the acquisition; it currently fails earlier because the installed cmark-gfm native binding is absent. Dependency repair is required before application acceptance.

## Compared designs and decision

A synchronous worker plus message cancellation cannot interrupt an executing statement. A new project-owned SQLite binding would duplicate an established Node ecosystem capability. Select the maintained sqlite3 Node-API package and its asynchronous query callbacks and direct native interrupt operation, with one application-owned bounded queue. Remove the database mode selector and worker execution owner from this application. Use one exclusive connection lease per operation, one serialized writer queue and a bounded set of read-only connections. Authentication, public reads and mutations share this owner.

Official references: [node-sqlite3 API](https://github.com/TryGhost/node-sqlite3/wiki/API), [native interrupt implementation](https://github.com/TryGhost/node-sqlite3/blob/master/src/database.cc), [SQLite interrupt contract](https://www.sqlite.org/c3ref/interrupt.html). SQLite interruption affects every active statement on a connection and may arrive too late to prevent completion; therefore connections cannot be multiplexed and cancellation does not retroactively undo a committed effect.

## Boundaries and invariants

- The database service owns all handles from successful open until acknowledged native close. No worker, synchronous production fallback or runtime selector remains.
- All SQL and transaction callbacks originate in trusted application code; values are bound parameters. Read handles enforce query_only. Writes and transaction callbacks exclusively lease the writer.
- Queued cancellation removes a job before dispatch and creates no database effect. Active cancellation invokes native interrupt while the lease remains held until the native callback and transaction cleanup complete. A cancellation request alone is not an interruption acknowledgement.
- Native completion wins a race if the statement already committed. Do not report a canceled write merely because the signal became aborted after successful native completion. An uncommitted transaction checks cancellation before commit and rolls back; rollback is not suppressed by the canceled request signal.
- A signal remains associated with its lease only. Release detaches listeners before the next lease, so stale cancellation cannot interrupt another request. A pre-dispatch abort is rechecked before native work.
- A transaction callback cannot outlive its lease. Its query methods reject after callback settlement. Only sequential awaited queries are allowed; concurrent operations or early callback return with outstanding native work fail and retire the connection after native completion. Nested leases from transaction callbacks are prohibited by the API contract.
- Queue saturation rejects admission. Failed initialization closes every opened handle. SQL errors propagate. Failed rollback poisons admission; close still attempts every handle and reports aggregate failures.
- Shutdown rejects new admissions, removes queued jobs and interrupts active jobs, waits for callbacks/rollback, performs the selected checkpoint policy and awaits native close. Close returns one shared promise. HTTP shutdown aborts request contexts before waiting for listener/database retirement.
- HTTP request contexts use AsyncLocalStorage to carry an AbortSignal through ordinary asynchronous handlers, including authentication. Socket abort or an unfinished response close cancels that request. Normal response completion removes hooks. SIGTERM cancels all active contexts. AsyncLocalStorage owns context propagation, not native handles.
- Storage journal mode, FULL synchronization, 100 ms busy timeout, normal locking and checkpoint policy remain explicitly verified. SQLite engine/package identity is new and must be retained in evidence; old measurements are historical.

## Product placement and cost

The benefit is ordinary backend responsiveness, cancellation and consistent authentication/database ownership. Agents gain one explicit queue/lease/failure boundary to inspect. This belongs in the Node reference application, not VJ core or standard library. The cost is one pinned native dependency and a queue/lease module replacing the worker protocol and duplicated synchronous paths. No expected speedup is claimed.

## Migration and acceptance

Implement the new owner and real native cancellation tests, wire all database consumers including auth, remove the old worker owner and selector, adapt affected tests, and verify actual application startup/shutdown. Retain failing baseline logs. Required checks include pre-aborted/queued cancellation without effects, observed active SQL interrupted with SQLITE_INTERRUPT, transaction rollback and subsequent reuse, stale signal isolation, serialized writers, queue limits, close during active/queued work, failed startup cleanup, effective storage settings and authentication token lifecycle. Full Blog dataset/effect/background-work differential qualification follows; standalone Node tests do not close that gate.

## Driver qualification refinement before acceptance

The first sqlite3 6.0.1 candidate passes basic cancellation but fails required signed-64-bit value fidelity: a bound BigInt becomes NULL and a large INTEGER read rounds silently. The actual probe and intermediate package identities are retained. Reject this candidate rather than narrow IDs, cast application SQL or introduce a compatibility shim. Select [AppThreat's maintained Node SQLite rewrite](https://github.com/AppThreat/node-sqlite3), pinned @appthreat/sqlite3 9.1.0, with native BigInt binding and mixed integer reads. The same exclusive lease/native interrupt invariants apply; all owner and affected application tests must run on this actual dependency. Integer extremes, blobs and failed rollback/outstanding work are explicit acceptance cases.
