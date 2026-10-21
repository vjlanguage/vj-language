# HTTP cancellation under a blocked database effect

Status: synchronous-root cancellation repaired; full host cancellation acceptance failed and remains active.

## Baseline and attribution

The ordinary service acquisition passed source/program/AOT CRUD and clean shutdown,
but did not establish cancellation after a request enters a blocked host effect.
A closed client socket and a healthy subsequent listener are insufficient proof:
the handler might never have been admitted, or an abandoned write might commit later.
No performance bottleneck or quantitative improvement is claimed in this change.

The selected boundary is the existing HTTP coordinator -> scheduler cancellation ->
typed database service -> native database job. No new scheduler, cancellation owner,
execution selector or application endpoint is needed. An external SQLite connection
holds BEGIN EXCLUSIVE in the actual rollback-journal database while authenticated
Blog post creation reaches a required database query. BEGIN IMMEDIATE blocks the
transaction-control call rather than producing the query parking evidence required
here; that initial experiment is retained and did not pass. The checked program and actual application stay intact.

## Compared designs and invariants

[Go net/http Request.Context](https://pkg.go.dev/net/http#Request.Context) associates
incoming request cancellation with client connection closure. SQLite documents
[busy-handler retries](https://www.sqlite.org/c3ref/busy_handler.html) and
[interrupt lifetimes](https://www.sqlite.org/c3ref/interrupt.html) separately. The
selected VJ design retains its existing scheduler/host cancellation ownership and
parked SQLite retry mechanism; this acquisition does not introduce a cross-thread
interrupt or claim to undo a committed effect.

Use existing opt-in process trace metrics to observe the first parked completion
for a native job ID and accepted cancellation of that job. Observe admitted and
successfully aborted HTTP transport IDs at the existing coordinator boundary.
Numeric IDs are scoped to their current process/owner. No tokens, SQL parameters,
request bodies or credentials enter runtime trace records. These observations never
select or change dispatch. Record a first-park observation at most once per job;
when tracing is disabled, no trace mutex or output is touched. Worker threads do
not publish these observations: parked completions cross the existing result queue
and all records are emitted on the execution owner.

Cancellation acceptance requires a positive observation of the blocked job before
client reset, HTTP cancellation and native cancellation before releasing the lock,
a socket with no early bytes/EOF immediately before reset, no persisted abandoned
post before or after release, and a validated later create/
delete on the same real API. The cancelled request counts as zero responses.
Source, program and AOT must each pass separately; clean final shutdown and a final
SQL check guard against a delayed abandoned write. Cancel-after-commit semantics,
interrupting an actively executing query, overload and general shutdown races remain
separate checks. Trace absence, timeout, early response or forced termination fails
this acquisition rather than proving cancellation.

The trace owns no managed roots, futures, native leases or callbacks. Its one
per-job diagnostic bit ends with the native job. Publication/failure ordering,
retirement, SQLite cleanup and scheduler fallback remain owned by existing code.
Build and maintained database/product checks verify linkage and unchanged ownership;
real listener evidence verifies the intended cancellation sequence. All performance
values and Node ratios remain unknown; the full replacement gate remains incomplete.


## Confirmed cancellation boundary defect

The BEGIN EXCLUSIVE experiment positively observed a parked query, then reset the
real client. The ordinary process failed with `job cancellation requires its
unsettled root producer`. Scheduler cancellation unconditionally calls the async
producer boundary, even though admitted synchronous root slots explicitly own
`synchronous_result` instead of a producer. Failure/normal retirement already
separate those two root contracts; cancellation must do so too.

Invariant: validate current owner/slot/generation/phase exactly as before. An
asynchronous root must settle its existing producer once. A synchronous root must
not fabricate a Task producer; releasing its execution destroys the actual nested
frames/producers and waiter registrations through existing ownership. The caller
keeps its result buffer, but cancellation publishes no successful result. A stale
identity must still fail; capacity must be reusable after cancellation, including
under allocation failure. This is a scheduler fix for all consumers, not HTTP
special handling. Host-operation cancellation and detached child ownership remain
independent obligations and must not be claimed from successful slot retirement.

The maintained database suite uses side-effecting `assert` initialization and
crashes with assertions removed by ReleaseFast. Replace test-only assertions with
the existing unconditional VJ_TEST_REQUIRE boundary before accepting its results.
This changes no product assertion or runtime policy.

## Current result and next owning boundary

Evidence: `docs/plan/evidence/service-cancellation-20261015T031855Z/`.
The source acquisition `gate-source-v2` observed a parked native job and failed the
whole process on HTTP disconnect because a synchronous root lacked an async
producer. The scheduler repair passed the maintained product regression, including
Ready/Running root cancellation under injected allocation failure, stale identity
rejection, empty cancelled result and reuse of a one-slot scheduler.

`gate-source-v3` observed native job 58 parked, HTTP transport request 31 admitted
and subsequently aborted, then failed on missing native cancellation. These IDs
belong to different domains and are not compared for equality. Isolation establishes
the connection: one outstanding API request, no other concurrent API requests,
worker stopped, and no parked database observation before this request's boundary.
The socket had no early bytes/EOF immediately before reset. Matching prior terminal
records are forbidden; acknowledgements must follow the reset metric boundary.
The final process exited cleanly with zero forced termination, and all 3,816
recorded acquisition input identities remained unchanged. This proves repair of
the fatal root cancellation path, not successful database cancellation.

Source attribution confirms the next gap: Task-store producer settlement notifies
waiters, while execution/frame retirement drops waiter registrations; neither maps
execution cancellation to the database service's existing native cancellation API.
A parked native effect can therefore remain pending after its request execution
has retired. The full replacement gate stays failed. Program/AOT cancellation
acceptance must wait for the owning propagation fix, rather than repeating a known
source failure and claiming narrower success.

The next design must identify operations produced within an execution cancellation
scope, propagate the same scope through attached async children and host effects,
and invoke the actual effect owner's cancellation/retirement boundary. It must
separate shared borrowed Tasks and independently owned background work from owned
children. Cancelling every pending database job, cancelling an arbitrary borrowed
awaited Task, or adding a request-only runtime would violate the target contract.
Settled effects are not undone; worker in-flight completion must still acknowledge
and release resources before shutdown/collection acceptance. These requirements
remain unimplemented here and are not evidence of an achieved cancellation model.

ReleaseFast also exposed a second stale test oracle after assertion repair: a fixed
13-signature expectation predates the synchronous query host contract. The suite now
checks the actual declared database host catalog rather than an obsolete count.
Both raw failures are retained; they were test defects, not evidence that database
semantics passed previously in ReleaseFast.


ReleaseSafe product regression passed, but the newly unconditional database suite
failed its WAL profile observation: requested `wal-full-local`, observed journal mode
`delete`, synchronous value 2. The mismatch-only diagnostic and both raw runs are
retained. Its root cause is uninvestigated; do not classify it as a test-only issue
or claim ReleaseSafe database acceptance. It is an additional explicit gate gap.
