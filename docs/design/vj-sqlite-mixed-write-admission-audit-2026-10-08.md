# SQLite mixed-write admission audit

Status: ordinary-product failure reproduced; fair writer admission is integrated in the C++ service and passes selected component gates. Product correctness and sustained performance remain unqualified.

## Fixed failure

The unscored calibration uses D14K-post-lifecycle/v1, four writers, twelve readers, 100 cycles per writer and 100 repetitions of seven independent read cases per reader. `evidence/cpp-mixed-duration-calibration-20261008T065449Z/` fails a VJ PATCH with HTTP 500 after 10,463 valid responses and 146 completed lifecycles. The original acquisition retained forced-cleanup evidence and its database. No load reduction or timeout increase was applied.

A separate instrumented ordinary-source diagnostic, `evidence/cpp-mixed-sqlite-failure-diagnostic-20261008T065810Z/`, also fails PATCH. Its complete native ledger admits and retires 41,557 jobs with zero dropped rows. Three native errors are SQLITE_BUSY (code 5): two nullable nontransactional executions (operation 49) and one nullable transactional execution (operation 50). Worker wall times are 107.463, 118.839 and 114.092 ms respectively, with approximately 0.065–0.068 ms worker CPU. This proves native lock waiting, not expensive SQL computation, for those operations.

The diagnostic server exits zero after SIGTERM and its process group terminates. The failed HTTP cohort remains failed. Capturing terminal native records required repairing the collector's failure cleanup to request graceful shutdown before bounded forced retirement. This collector repair does not repair the product failure.

C++ native rows use CLOCK_MONOTONIC; Node client receipts use its high-resolution clock. A post-acquisition probe observes an approximately 4.43-second offset on this host. That probe is not an acquisition-time clock calibration, so individual rows are not asserted to belong to a specific HTTP request solely by raw timestamp overlap. Future cross-layer acquisition must bracket clock mapping explicitly.

## Confirmed source boundaries

Both products use deferred BEGIN and the same 100 ms SQLite busy timeout. Node executes trusted post/taxonomy descriptors as one worker transaction batch through `nodeVjblogTransaction.cjs`. VJ retains one lease but yields between separate native statement jobs. The latter can extend lock ownership through language scheduling and host publication. The magnitude and owner of that extension are not yet quantified.

Nullable execution converts a native error to a null value; the application substitutes -1 and returns a generic internal-error response. The native error category is therefore lost at that boundary. Two busy failures on operation 49 also mean successful HTTP responses alone cannot prove best-effort audit revision persistence. The lifecycle oracle checks revisions independently.

[SQLite transaction documentation](https://www.sqlite.org/lang_transaction.html) specifies multiple readers but one simultaneous writer, and distinguishes deferred transaction admission from acquiring a write transaction. This constrains pool/transaction admission; additional worker threads do not create concurrent SQLite writers.

## Alternatives to quantify before implementation

| Mechanism | Required boundary and cost | Disposition |
|---|---|---|
| Increase busy timeout | Leaves lock holding, queue progress and erased errors unexplained; may lengthen failure latency | Not a root fix |
| Change BEGIN to IMMEDIATE alone | Moves contention to begin; cannot ensure the accepted owner progresses or releases promptly | Insufficient alone |
| Explicit write-intent admission | Fair per-database writer ownership before scarce leases; cancellation, external contention and read-to-write upgrades need explicit rules | Investigate with owner/lease timeline |
| General typed native transaction batch | One accepted lease/worker job with bound parameters and validated result references; rollback/commit and publication remain owned | Compare against existing Node mechanism; not a benchmark-only path |
| Typed database errors | Preserve code/category and transaction state through the source boundary; define busy versus internal failure | Required error-contract investigation, not a scheduling fix alone |

Backend benefit is dependable concurrent writes and bounded lock ownership. Agent benefit is explicit transaction intent, typed failure and verifiable retirement. Placement is database scheduling/ownership in runtime and a bounded public database contract in the standard library; application SQL remains application-owned. Correctness and external-lock behavior must be preserved, and Rust remains untouched.

Both Node controls subsequently passed exactly the failed configured counts: 14,000 responses, 400 lifecycles and 2,400 revisions each; independent replay and final identities passed in `evidence/node-mixed-contention-controls-20261008T070040Z/`. Their 24.407/22.716-second phases are calibration only. Next associate lease/transaction ownership, native execution and language scheduling without conflating clocks. Compare options using lock-held duration, useful worker CPU, queue progress, failure categories and final state. Preserve this failed generation before any replacement.


## Required ownership observation before selecting a fix

Extend the existing opt-in native job ledger with the accepted transaction identity (the service-local begin job identity), physical connection slot and lease generation. Capture these on the scheduler owner before moving the lease into an accepted request; do not sample mutable connection state on the host or use pointer equality as a new authorization rule. Preserve original job/epoch identity and admission/execution/publication/retirement timestamps. No lifecycle transition, error fallback, timeout or SQL policy changes belong in this observation.

The additional fields must let an investigator reconstruct first-write to commit/rollback intervals, determine whether a failed contender occupies a worker while the accepted lock owner is queued or suspended, and distinguish independent audit writes from core transaction jobs. Bracket client/native clock mappings at acquisition start and end. Test reused slots/generations and normal/failed begin/commit/rollback publication. This is internal diagnostic metadata; ordinary product ownership and source semantics remain the authority.


## Native progress during contention: hypothesis correction

The retained same-clock ledger shows that the other worker continues rapidly while each failed write waits: 1,959/2,093/2,012 native jobs complete and 121/129/124 commits succeed during the respective 107.463/118.839/114.092 ms waits. The first concurrent commit completes after only 0.332/0.310/0.350 ms. Maximum concurrent commit execution durations are 0.272/0.665/0.798 ms. There is one successful database-open job in this service. Exact rows and calculation scope are retained in `contention-progress-analysis.json`.

This contradicts a simple explanation that one accepted transaction fails to progress for the entire timeout. Transactions continue committing, yet a competing operation exhausts SQLite's busy wait. The primary candidate is unfair internal writer admission: a fast lane repeatedly reacquires the SQLite writer while a contender sleeps/backoffs. The current implementation has connection admission and statement jobs, but no fair database writer owner spanning transaction lifetime. A transaction batch alone does not establish fairness; faster batches may still let an admitted contender be overtaken.

Before implementation, make writer intent and ownership explicit. Compare a fair asynchronous writer permit before scarce connection acquisition, retained through commit/rollback/retirement, against the current implicit competition in SQLite. Cover standalone writes as well as transactions so audit writes cannot be bypassed by newer transactions. Read-only work must remain concurrent. Arbitrary SQL requires authoritative SQLite statement classification or an explicit validated read/write contract; do not infer intent by SQL prefixes, serialize every read, or add a post-route special case. External writers retain their documented busy behavior.

Writer admission must stop being eligible on cancellation, preserve FIFO position for live owners, never occupy a native worker while merely waiting for an internal permit, and release only after native transaction retirement acknowledgement. Read-to-write upgrades and opaque source capabilities need an explicit contract. These are design requirements; the candidate has not yet been implemented or verified.


## Mature mechanism and integration proposal

[Tokio Semaphore](https://docs.rs/tokio/latest/tokio/sync/struct.Semaphore.html) separates asynchronous waiting from owned permits and grants permits in request order. Its documented multiple-permit head-of-line cost is avoided here by one writer permit per database pool. VJ can borrow that ownership/fairness mechanism in C++; no Rust runtime or code change is selected. A permit alone does not define SQLite transaction semantics or native retirement.

The proposed integration preserves a one-job concurrent read path. Default write-capable transactions request FIFO writer authority before a scarce connection and retain it until commit/rollback/native cleanup acknowledgement. Standalone execution requests the same authority. A generic query may contain INSERT RETURNING or writable pragmas, so authoritative SQLite statement classification must occur before effects. A read-only statement can execute normally; a classified write without authority must return an owned admission continuation, release scarce connection/worker ownership before waiting, and resume the retained SQL/parameter recipe once admitted. No lexical SQL heuristic, route selector, benchmark-only SQL path or blanket read serialization is acceptable.

The continuation must preserve exact task/job identity and input accounting, acknowledge each accepted native attempt once, and avoid settling the guest task on the preparation/admission transition. Schema reprepare, rollback failure, cancellation, pool close and generation reuse need explicit gates. The implementation order is the permit/retirement owner, general native statement admission protocol, source transaction/service integration, representative mixed-write correctness, and only then equivalent scored performance. Architecture review is pending; this remains a proposal.


## Architecture review disposition

Read-only review accepts the direction with two required ownership corrections: FIFO writer authority must also reserve the next available connection for the eligible head writer, and transaction authority must be retained by transaction state/retirement ownership rather than a transient statement Job. Concurrent readers can use remaining slots; they cannot repeatedly consume the reserved slot. A live waiting writer never occupies a native worker.

Keep deferred BEGIN and the existing 100 ms external-busy behavior in this change. Internal writer authority controls VJ admission; it does not claim to reserve SQLite against external connections before the first write. Read-only query execution remains one native operation. For writable generic query classification, finalize/reset the prepared statement before returning its lease, retain only detached SQL/parameters while queued, and reprepare/revalidate after reacquisition. No borrowed statement survives release of its connection.

Classification assumes the current supported SQLite surface: the authorizer rejects transaction-control SQL, PRAGMA, ATTACH and DETACH, and the runtime exposes no application-defined SQLite functions/modules that indirectly mutate storage. Expanding that surface requires a fresh admission review. Normal terminal completion releases writer authority only after transaction inactivity is confirmed; failed/abandoned transactions retain it through cleanup receipt readiness.

The next implementation boundary is pool writer tickets and connection reservation plus transaction retirement pins, followed by the generic statement admission continuation. Its correctness gates include FIFO progress, cancelled waiters, retained authority during rollback, no early release on SQL failure, writable RETURNING, concurrent read progress, close/cleanup failure and external-lock timeout. The original failed mixed workload remains the product acceptance gate.


## Pool component implementation checkpoint

`SqlitePool` now owns intrusive FIFO writer tickets under its existing state mutex. Queued/granted-unbound writers reserve the last available connection; a bound writer leaves spare connections available to reads. Foreign/repeated ticket use is rejected. Bound authority cannot be destroyed until its recorded lease generation retires. Ticket and lease allocation failures preserve queue/slot invariants.

[ASan/UBSan component evidence](../plan/evidence/cpp-writer-admission-component-v2-20261008T072439Z/README.md) (unavailable) and read-only C++ review pass. This API is not yet called by `DatabaseTaskService`; transaction cleanup pins and writable-query classification remain implementation work. The production binary and its failed workload are unchanged.


## Service integration component checkpoint

The C++ database service now requests FIFO writer authority before connection admission, retains transaction authority through native cleanup receipts, and resumes writable generic queries only after authoritative SQLite classification and fair admission. Read-only queries keep their one-attempt native path. Cancellation and retirement retain the accepted ownership boundaries. Rust is unchanged.

Completion drain collects ready retirement receipts before dispatching waiting jobs. This ordering releases the previous writer ticket before the next eligibility scan in the same owner turn; the reverse ordering could leave a successor waiting without guaranteed new notification. A deterministic service regression observes the next writer lease when the prior task settles. Generic INSERT RETURNING also passes through the service continuation.

[ASan/UBSan acquisition](../plan/evidence/cpp-writer-handoff-green-20261008T074209Z/README.md) (unavailable) passes all four selected component targets, with unchanged input hashes and retained source snapshots. Read-only C++ review reports no further actionable finding in this integration scope. The earlier red record contains CTest exit 8 but lacks stdout/stderr, so the precise failing assertion is not independently established.

These are component results. Rebuild the ordinary ReleaseFast product, rerun semantic/read/write gates, and reproduce the original four-writer/twelve-reader workload before claiming the production failure fixed or scoring performance.


## Fair writer ordinary-product qualification — 2026-10-08

[New binary qualification](../plan/evidence/cpp-fair-writer-product-20261008T074341Z/README.md) (unavailable) passes the guarded ReleaseFast build, 121 semantic commands, 1,116 expanded source/artifact/Node read responses and 32 write/fault cases. Recorded build inputs and the binary stayed unchanged.

The original four-writer/twelve-reader configuration now passes all four lanes: 14,000 valid responses, 400 complete lifecycles and 2,400 audit revisions each. Persistence before and after graceful shutdown, process retirement and independent replay pass. The previous failing generation remains archived; this new single-round acquisition qualifies the fixed workload, not general concurrency or public cancellation.

Performance remains incomplete. VJ source/artifact write p95 is 97.439833/98.119875 ms versus Node synchronous 42.765916 ms (2.278446/2.294348 times); both individual floors fail. Node worker write p95 is 113.443 ms. One-round timing is diagnostic and cannot establish stable acceptance. Ten-round equivalent measurement is next; no advantage in another metric offsets these failures. Installation, broader failure/lifecycle, concurrency-64 and historical small-read CPU attribution remain open.
