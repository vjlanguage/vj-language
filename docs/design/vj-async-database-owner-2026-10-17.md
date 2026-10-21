# One native execution owner for asynchronous database effects

Status: implemented; scoped ReleaseFast/ReleaseSafe and ordinary three-lane service verification passed. Full replacement acceptance remains incomplete.

## Baseline and attribution

The ordinary HTTP coordinator automatically selects InlineReadQueries when no more
than one request remains. ComponentDatabaseService then executes DbQuery/DbQueryOrNull
with SQLite on the scheduler owner before returning its Task. Read-only SQL is not a
bounded-work proof; a statement may compute, decode arbitrary rows or wait for locks.
Retained ordinary traces show approximately 129–147ms scheduler turns around blocked
reads. Their performance acceptance is unknown, and they do not prove the historical
missing-reset failure's exact cause. The owning implementation directly confirms
that native query execution occurs inside asynchronous host submission.

[Node's event-loop guidance](https://nodejs.org/learn/asynchronous-work/dont-block-the-event-loop)
separates orchestration from potentially expensive native work. SQLite's
[statement read-only check](https://www.sqlite.org/c3ref/stmt_readonly.html) determines
write effects, not a CPU or waiting bound. Reject SQL-name heuristics, timeout tuning,
a different queue per tier or a permanent inline compatibility policy.

## Selected design and boundaries

All Task-returning database operations use the existing NativeDatabaseOperations /
SqliteWorkerQueue owner. Remove ReadDispatchPolicy, its constructor argument and
setter, the host forwarding method and HTTP request-count selection. Submit detaches
SQL/parameters and publishes the existing pending Task/input owner; workers execute
SQLite with existing pool/admission/busy-budget rules. Completion remains through
the normal owner-thread drain. No worker accesses managed values or Task state.

The explicitly synchronous database host effect retains its separate language-level
contract and the same resource/value owners. This change does not add or remove a
public VJ operation. It removes hidden synchronous execution from asynchronous APIs.
Checked source/program/AOT and promoted tiers call the same host effect owner.
Native fallback cursors, package identity and artifact formats do not change.

## Invariants, lifetimes and failures

- Accepted asynchronous query Tasks remain pending until owner completion drain;
  worker completion alone cannot publish a managed result during submit.
- Creation scopes and independent request scopes retain existing provenance.
  Immediate cancellation before drain suppresses result publication, even if the
  worker completed physically. Cancellation does not undo already committed effects.
- Pending records root detached input/capabilities/Task values until existing native
  acknowledgement and cleanup complete. No new scheduler, thread or GC root exists.
- SQL errors, nullable-query results, read-as-write admission, transaction affinity,
  pool retirement, connection storage policy and shutdown retain their boundaries.
- Submission/allocation failure exposes no partially adopted output or pending record.
  All existing allocation, GC, independent-scope and resource-release checks apply.
- No implementation fallback silently runs SQL on the event loop. Queue saturation
  and worker/publication failures use existing explicit failure contracts.

The core placement benefits backend/automation responsiveness and lets agents verify
one asynchronous host boundary. Complexity decreases by retiring the inline branch
and its policy plumbing. Worker wake/queue overhead may increase for tiny reads;
throughput, latency, CPU and memory consequences remain unknown until equivalent
post-correctness acquisitions. No new Node comparison is permitted.

## Migration and acceptance

First change the old inline test to require the selected pending/cancellable boundary
and retain its failure. Then remove the obsolete policy owner and replace its test
with asynchronous read completion and immediate scoped cancellation, independent
operation survival and subsequent healthy query/close. Retain existing SQL/nullable/
transaction/write-as-query semantics. Verify guarded ReleaseFast and ReleaseSafe
product/database suites, rebuild/install the ordinary CLI, and re-run source/program/
AOT Express/Blog gates with current input and producer identities. Keep the historical
reset observation open; this design does not claim its full attribution. Report fresh
fixed G/R/I/C/B/P states without percentages or estimated performance improvement.

## Verification checkpoint

Retained evidence: docs/plan/evidence/async-database-owner-20261016T234302Z/.
The old inline implementation fails the new pending-task assertion; stable final
Fast/Safe product and database suites pass. The current ordinary CLI validates
240 responses across source/program/AOT, including an independent HTTP request
before lock release in each lane. Cancelled requests count zero. The workload
expanded; prior 237-response acquisitions remain historical. Both source reviews
report no scoped correctness blockers. The original missing-reset blocker remains
open; no performance estimate or new Node comparison is produced.
