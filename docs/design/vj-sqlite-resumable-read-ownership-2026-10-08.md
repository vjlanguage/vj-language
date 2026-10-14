# SQLite read waiting and writer handoff

Status: worker/service integration and actual-BUSY handoff implemented in the selected C++ product. Component, ordinary correctness, and single-round mixed replay gates pass. Write p95 remains above twice Node synchronous. Ten-round performance acceptance is unmet.

## Evidence and objective

The bounded resource candidate failed ordinary mixed response correctness. The latest complete diagnostic ledger identifies a standalone search SELECT returning SQLITE_BUSY at sqlite3_step: 114.053 ms worker wall time, 0.190250 ms CPU, with four successful commit jobs overlapping its interval. Exact lock-holder identity remains unknown. The selected runtime has FIFO writer tickets, ordinary readers outside that queue, and synchronous native busy waiting. These facts support investigating reader progress during writer handoff; they do not prove a particular commit caused the failure.

The objective is still full mixed-workload acceptance: source and artifact startup, both Node comparison modes, every required floor in ten rounds, with write p95 reported separately. Removing this failure alone does not establish that objective or explain the entire historical write-latency gap.

## Mature mechanisms and limits

- [SQLite step](https://www.sqlite.org/c3ref/step.html) distinguishes retryable COMMIT/automatic-transaction operations from non-COMMIT operations inside explicit transactions, which require rollback on BUSY.
- [SQLite busy handlers](https://www.sqlite.org/c3ref/busy_handler.html) are not reentrant and cannot modify or close the calling connection. SQLite may skip them to avoid a lock-upgrade deadlock.
- [Tokio RwLock](https://docs.rs/tokio/latest/tokio/sync/struct.RwLock.html) orders readers and writers through FIFO admission, but documents nested-acquisition deadlocks. Transfer explicit queue ownership and cancellation behavior, not an exclusive permit around the whole VJ transaction.

## Separate authorities

### Current implementation evidence

Query/pool ownership passes the five selected ASan/UBSan gates in `docs/plan/evidence/cpp-owned-query-components-20261008T103603Z`. Worker/service integration passes nine selected gates in `docs/plan/evidence/cpp-cooperative-query-components-v2-20261008T105600Z`; its original observation assertion incorrectly rejected a deliberately injected premature Task settlement, which is retained and explained separately. Fresh full/window observations in `docs/plan/evidence/cpp-cooperative-query-observation-v3-20261008T105900Z` authenticate actual resumption and that exact injected failure. The strengthened retained-byte check reconciles ownership acknowledgements and SQL dictionaries.

The ordinary product `cpp-cooperative-query-product-20261008T105932Z` passed 121 semantic commands, 1,116 literal read checks and 32 write/fault cases, then crashed after 5,954 valid mixed responses. The matching binary UUID locates the main-thread fault in native ready-poll dispatch. A deterministic regression proves kqueue timer close left freed timer pointers in already-fetched event batches. The fix uses the same pending-event invalidation mechanism as native poll stop and passes the three selected timer/host/service gates in `cpp-native-timer-retirement-green-20261008T111222Z`. Fresh product generation and the unchanged mixed cohort remain required. No incomplete cohort provides a performance score.

The repaired generation passed all four mixed cohorts and independent replay (56,000 responses, 1,600 lifecycles, 9,600 revisions), but write p95 remained 114.368 ms for source and 113.399 ms for artifact versus 50.729 ms for Node synchronous: 2.254495 and 2.235384. Other applicable floors passed this single round, which cannot establish sustained acceptance.

The first candidate's poll-publication guard deferred writer binding throughout ordinary SQL execution and row decoding. That exceeded the intended conflict boundary. The next candidate retains `read_polling` for executor/lifetime checks but gates writer admission only on published `busy_read` or its exceptional cleanup hazard. The pool mutex linearizes that publication with subsequent writer binding. A writer already bound before publication may overlap the read; SQLite's connection/file locking remains authoritative, and the retained read retries after that writer progresses. An ordinary active read owns its connection slot, not an exclusive permit over every connection. No worker/connection budget change or early-lease retirement is combined with this experiment.

The deterministic normal-poll regression now requires a writer on a spare connection to begin while a pure test read function is paused. Actual BUSY, FIFO, timeout, cleanup, cancellation and close tests retain their existing obligations. Three selected ASan/UBSan gates pass. The fresh ordinary generation `cpp-busy-only-admission-product-20261008T113042Z` passes 121 semantic commands, 1,116 reads, 32 write/fault cases and all four mixed cohorts with independent replay. Write p95 is still 104.439/106.417 ms for source/artifact versus 41.828 ms Node synchronous, ratios 2.496892/2.544189. No ten-round score was started; no sustained performance gain is established. Worker and connection counts remain unchanged at two, and native leases still retire after managed publication.

1. The transaction capability owns its writer ticket and pinned connection until acknowledged retirement. This authority remains unchanged.
2. A native operation owns one connection lease, one compiled statement borrow, its bound parameters and detached result accumulation.
3. A short conflict/handoff scheduler governs execution opportunities. It must not interpret a transaction capability as permission to block all standalone reads throughout that transaction's lifetime.
4. The host owns Task publication and heap values. Native workers do not run application continuations or mutate the host heap.

A transaction that pins one connection and awaits a standalone read must retain its existing progress behavior. A blanket transaction-lifetime RW lock would introduce a wait cycle and is rejected.

## Candidate state machine

Accepted -> ready -> native execution -> completed -> owner publication -> retirement.

A verified eligible BUSY may instead transition from native execution to parked, retaining the exact statement and lease. Parked -> ready resumes that operation; it must not reconstruct SQL, rebind parameters, replay the application transaction, or republish already-decoded rows.

Initial eligibility must be narrow and explicit: authoritative sqlite3_stmt_readonly, SQLite automatic-transaction context, failure at step, and no previously exposed or duplicated result rows. Unsupported BUSY cases retain their current failure/transaction-retirement behavior. Non-COMMIT failures inside explicit transactions are never retried by this mechanism. Supporting resumable COMMIT is a separate reviewed transition.

## Ownership and failure invariants

- A lease generation and its statement borrow have one native executor owner at a time.
- A parked operation owns its statement, parameters and result bytes; the connection cannot return to the pool until the statement is finalized or returned to its compiled-statement owner.
- Finalization precedes lease retirement and reuse. Destructor member order alone is insufficient if the lease destructor first marks its slot available.
- Native step resumes under the connection's serialized access rules; a mutex cannot remain held by one thread and be unlocked by another worker.
- Owner cancellation removes queued admission, retires parked native state and acknowledges cleanup before releasing writer authority. It cannot publish success after cancellation.
- Preparation, allocation, queue rejection, native failure, deadline exhaustion, close and shutdown each have one terminal owner and one Task settlement.
- Unknown diagnostics remain unknown; owner retirement acknowledgement does not prove native cleanup success.

## Handoff and bounded waiting

An accepted or parked old read must receive an execution opportunity before successive new writer grants repeatedly bypass it. Existing in-flight readers, queued readers, transaction-pinned continuations, writer retirement and shutdown all participate in the design; a FIFO containing only writers is insufficient.

Waiting should not occupy native workers. Internal writer completion can wake eligible reads; external writers require a timer-driven retry opportunity and the existing nominal busy budget. Exact timeout semantics must be specified and compared with the current sqlite3_busy_timeout behavior, which budgets native sleeps rather than promising exact wall-clock completion. Neither indefinite retries nor a silently shortened external-lock budget is allowed.

The component ownership model now exercises external-lock success, budget exhaustion, cancellation, close, shutdown and zero-budget behavior. Product qualification remains required. SQLite cache spill can retain EXCLUSIVE ownership before COMMIT; a gate covering only COMMIT cannot be assumed sufficient. File identity, separate pools and external processes must be distinguished from per-pool writer coordination.

## Required falsification gates

### Worker and service transitions

The worker prepares a query once, polls its owned frame, and returns either a terminal completion, a detached write-classification recipe, or a parked-read request owning the same lease and frame. A parked completion is not a Task settlement. The host retains the original job identity, SQL bytes, admission charge, connection generation and cancellation work. Resubmission never reacquires a connection or repeats preparation/binding.

The service schedules a positive one-millisecond retry opportunity through its single source-owned timer. It charges actual parked duration against the connection's configured busy budget, excluding native execution; after budget exhaustion it permits one final native poll and prohibits further parking. This replaces SQLite's cumulative native sleeps with bounded cumulative host waiting, not an exact request wall-clock deadline. Zero-budget connections do not receive additional parked waiting. Queue delay and initial preparation remain separately observable. Explicit-transaction non-COMMIT BUSY and writable statements retain the synchronous native failure policy.

Every standalone query retains cancellation work before native admission. Discarding a queued or parked frame transfers it to native cleanup. Job ownership, host work and cancellation acknowledgement remain live until the lease retirement receipt is ready. Shutdown joins workers, discards all service-owned requests, joins cleanup, and only then retires remaining jobs. Normal successful reads release their frames before publication. Closing admission still waits for already accepted operations.

Diagnostic worker intervals continue to describe the final attempt only. An explicit optional extension reports attempt count, summed active native wall/CPU, and parked duration; parked intervals are never inserted into a worker CPU-clock scope. Instrumented timing is not a scored performance result.

### Host wakeup ownership

A completion source owns at most one replaceable one-shot native timer. Only the host owner thread arms, cancels, or removes it. Timer expiry causes the ordinary host post-handler to drain registered sources; it does not settle a Task or execute a database operation. The source checks authoritative deadlines and query states. Removing the source closes its timer before releasing callback storage. The timer retains the native loop only until expiry or cancellation, then closes itself. Accepted database operations independently retain host work until settlement. The selected kqueue/epoll implementation does not provide balanced close accounting for fallthrough timers, so this owner uses a counted timer. Positive delays must fit the native timer's integer-millisecond range; invalid delays and unknown source identities are rejected before mutation. Allocation failure leaves the source registered with no newly accepted timer. This is a prerequisite for external-lock retry, not a database retry policy or performance result.

- Same statement ownership across BUSY and resumption; no duplicated rows, SQL effects or Task publication.
- Cancel/close/shutdown at each state; no statement surviving lease reuse or pending native work surviving acknowledged retirement.
- Allocation and queue-admission failures leave no borrowed program or stranded permit.
- Transaction-pinned standalone reads, explicit-transaction BUSY rollback and externally held locks preserve their contracts.
- Both full and window diagnostics authenticate SQL, lease generation, operation phase and retirement.
- Rebuild and authenticate ordinary source/artifact products. Run semantic, literal reads and write/fault gates before the unchanged four-writer/twelve-reader mixed workload.
- If correctness passes, run all ten rounds and retain absolute values, variation and every failed ratio. Reject numerical improvements from incomplete cohorts or instrumented timing.

## Product assessment

Backend value is predictable request completion under database contention. Agent value is an explicit state machine with ownership and failure evidence. Placement is C++ database execution/admission infrastructure, with no new language feature, route-specific priority, prepared benchmark lane or Rust changes. Complexity includes resumable native ownership, cancellation and timers; a smaller handoff-only design is preferable if evidence proves it sufficient without violating these contracts.

## Narrow the next implementation after falsification

The whole-reader-drain experiment passed response correctness but failed write latency, including with four workers. Its reservation-to-binding p95 rose to 14.136 ms from the baseline diagnostic's 0.064 ms. Do not repeat an all-reader lease barrier. Register only actual eligible native step-BUSY ownership for conflict handoff; ordinary in-flight read computation remains concurrent with a transaction's RESERVED phase.

The first implementation should introduce one canonical owned native read state containing the exact compiled-statement borrow, bound values, detached result accumulation and connection lifetime. Existing synchronous C++ query calls and asynchronous product polls must use that same SQL execution implementation. Waiting policy can differ for a synchronous embedding caller, but there must be no alternate product selector, duplicate SQL executor or benchmark path.

A cooperative product poll may temporarily suppress native busy sleeping only while holding serialized connection access, then restore the configured native policy before yielding. It must capture actual SQLITE_BUSY at step, authoritative read-only status and automatic-transaction context, and initially resume only before any result row has been decoded. Other errors and explicit-transaction non-COMMIT BUSY retain failure/rollback. Preparation, binding, decoding and finalization must not be repeated as a SQL replay shortcut.

A parked native read retains its lease generation. Its cancellation must transfer unfinished statement destruction to native cleanup before marking that slot reusable; close, shutdown and writer authority release cannot race statement reset/finalize. No thread-owned mutex or thread-CPU timing scope may span a park and resume on another worker. Connection destruction or explicit close while an owned operation remains live needs an explicit lifetime/borrow rule.

Timer ownership, internal-writer wakeup, retry/deadline accounting and admission of later writers must be implemented as one cancellation-safe state machine. The existing nominal external-lock budget must be preserved and tested, while acknowledging native busy_timeout budgets sleeps rather than guaranteeing exact wall-clock completion. Native diagnostic attempts must distinguish active worker time from parked spans instead of silently treating several polls as one uninterrupted worker invocation.
