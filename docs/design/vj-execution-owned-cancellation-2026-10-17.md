# Execution-owned cancellation

Status: contract recorded before implementation; scoped implementation and acceptance
completed. Full replacement lifecycle acceptance remains open.

## Baseline and cost attribution

The ordinary Blog source request is admitted and parks on an externally locked
SQLite query. Client reset retires the HTTP root but does not call native database
cancellation. The previous root-producer defect is repaired; missing execution-to-
host ownership is now the confirmed root cause. Rerun and preserve this failing
ordinary service gate before implementation. No Node comparison or performance
acceptance is authorized. Runtime cost is unknown; attribution here is the missing
ownership edge, not an estimated timing benefit.

## Compared designs

Go's [CancelFunc](https://pkg.go.dev/context#CancelFunc) separates cancellation
signalling from waiting for work to stop. Tokio's [CancellationToken clones](https://docs.rs/tokio-util/latest/tokio_util/sync/struct.CancellationToken.html)
share a cancellation request across related work. SQLite's [interrupt contract](https://sqlite.org/c3ref/interrupt.html)
requires connection lifetime discipline and distinguishes committed work from an
interruptible operation. These support an explicit execution-owned cancellation
scope and existing native acknowledgements; they do not justify cancelling an
arbitrary borrowed awaited Task or interrupting a connection without its owner.

Reject a scan cancelling all database jobs, request-specific callbacks, per-tier
cancellation implementations, and cancellation of borrowed awaited Tasks. Reuse the
existing managed Task store to bind creation provenance to one opaque execution
scope. The scope contains an owner identity and one cancellation request bit, no
managed values, resolver directory, scheduler, thread, or physical operation table.
The existing native inbox/database registries remain the physical retirement owners.

## Boundaries and invariants

- Each independently admitted scheduler root acquires a fresh scope. Attached
  async jobs inherit the executing root's scope; fused/direct/native calls use
  that same scope. Internal scheduler cancellation retires that execution group.
- The Task store installs the scope only while advancing a scheduler turn or
  completing its effect (including native/inline host admission), via an owner-
  thread RAII lease. Restoration happens on success, failure and exceptions.
- A Task records the active creation scope at publication. Merely awaiting or
  passing a shared Task never adopts it into another scope. Tasks created outside
  an execution scope remain independently owned. Normal root completion does not
  implicitly cancel returned/background Tasks; explicit group cancellation does.
- Independent HTTP requests and the server entry root have different scopes.
  Cancelling a request cannot cancel the server or another request's operations.
- Cancellation marks the scope without allocation and increments a store-local
  epoch. It retires attached scheduler jobs using existing producer/frame/waiter
  rules. Synchronous roots do not fabricate Task producers.
- Database, timer and generic native service drains observe creation-scope
  cancellation. Database cancellation is requested before taking native outcomes.
  A logical cancelled Task is not evidence of physical retirement: retain native
  job/input/lease roots until their existing owner acknowledges and cleanup drains.
- Generic native operations forward to the existing inbox ticket cancellation;
  workers receive no scope, managed value or Task-store access. Already running
  noninterruptible work may finish physically, with cancellation suppressing result
  publication. Already committed effects are not undone.
- Task settlement checks creation-scope cancellation immediately before terminal
  publication. A completion builder may request cancellation after native drain
  begins; neither a successful result nor a rejection may then replace cancellation.
  Fulfillment still validates its canonical owner before this decision. Cancelled
  settlement does not seal or publish a result and does not allocate a diagnostic.
  Physical native acknowledgement and resource retirement remain mandatory.
- Timer cancellation removes even far-future entries and restores the heap. Epoch
  checks bound scanning to actual cancellation changes, not every service turn.
- Scope handles are reference-counted and owner-bound, contain no Task references,
  and introduce no GC roots or cycles. Their lifetime may outlive a scheduler slot
  until all created pending Tasks retire. All access remains on the execution
  thread; native worker acknowledgement remains through existing queues.

## Failure, fallback and migration

Allocate a new root scope before publishing/reserving a scheduler slot. Inherited
scope copies and cancellation require no allocation. Reject admission into a
cancelled scope. Allocation failure must leave no reserved slot, Task publication
or partial parent mutation. Cancellation failure must remain observable and preserve
retained native owners for drain/retry. Completed operations can suppress logical
publication without pretending to undo committed effects.

The scoped host contract applies to the single Task/scheduler path shared by all
execution tiers. It changes no checked package format or rooted cursor fallback.
Add no eligibility cache, legacy adapter or product selector. Roll out Task-store
scope provenance, scheduler entry/effect binding, and native-owner observation
before accepting any application result.

## Acceptance

1. Maintained tests: independent scopes/requests; borrowed Task not adopted;
   attached async inheritance; synchronous and async group cancellation; owner
   mismatch; scope restoration after exception; cancelled-scope admission failure;
   slot reuse and cancellation under forced allocation failure.
2. Timer and generic native tests: scoped cancellation, unrelated operation
   survival, input/lease retention until acknowledgement, no stale successful
   publication and successful retirement/close.
3. Database tests: parked query cancellation before releasing the external lock,
   unrelated service Task survival, no abandoned write and healthy subsequent
   work. Preserve transaction cleanup and failure cases.
4. Real full Blog service gate: source, checked-program and AOT separately,
   positive parked observation, pending socket before reset, matching cancellation
   acknowledgements after reset, persisted-effect checks, recovery create/delete,
   graceful API/worker shutdown and final SQL integrity. The cancelled request
   counts as zero responses.
5. Guarded ReleaseFast and ReleaseSafe maintained suites and current producer
   identities. The independent WAL profile mismatch remains a separate failed gate
   until attributed and repaired; it cannot be waived by cancellation acceptance.

Expected improvement: correct execution-to-host cancellation and bounded release of
abandoned work. Quantitative speed/memory improvement remains unknown. Update fixed
G/R/I/C/B/P indicators only from newly authenticated evidence; do not close the
whole lifecycle condition or overall goal from this change alone.


## Verified checkpoint

Evidence: `docs/plan/evidence/execution-cancellation-scope-20261016T223918Z/`.
The original service baseline failed for missing native cancellation. A new Task
settlement regression failed before the terminal guard and passed afterward.
ReleaseFast product/database and ReleaseSafe product suites pass. ReleaseSafe
executes the new database isolation case successfully, then fails the independent
WAL profile case. All three ordinary service lanes pass the scoped 237-response
gate, including blocked-effect cancellation, absence of abandoned writes, recovery
and graceful exits. No Node comparison or quantitative performance claim is made.
