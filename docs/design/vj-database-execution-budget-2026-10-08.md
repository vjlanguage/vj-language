# Bounded database execution budget

Status: four-worker/four-slot candidates rejected, including the new composition with actual-BUSY query resumption. Independent constructor budgets remain implemented; ordinary product defaults are restored to two workers/two file slots. No budget performance acceptance.

## Independent-budget experiment and rejection

The actual-BUSY generation passes semantic, literal response, mutation/fault, and four-way mixed replay gates, but source/artifact write p95 remains 104.439/106.417 ms versus 41.828 ms Node synchronous. Counts are still two workers and two file connections. These paired results do not identify a new exclusive CPU cause and do not qualify ten-round acceptance.

Separate the service's worker count from its immutable per-pool file connection count. Validate file limits in the constructor before starting cleanup or execution workers; reject values below two or above 64. Preserve one connection for private in-memory databases. The rejected candidate resolved the platform hint once into 1–4 workers (unknown hint used two) and independently supplied max(2, workers) file slots. Current selected product construction explicitly supplies two workers and two file slots. The constructor accepts each count independently so fixed-worker connection comparisons do not require an alternate executor or runtime selector. Four workers/four file slots is a candidate, not an optimum. This changes neither SQL, durability, transactions, result work, nor public VJ APIs.

Validate one worker/two file slots by retaining a transaction while an independent read completes before rollback. Verify zero/unavailable, single, intermediate and capped platform hints, invalid connection limits, memory behavior, cancellation and teardown. Rebuild the ordinary product and run all correctness gates before the unchanged mixed cohort. No successful earlier generation is credited to this candidate. If calibration fails, obtain fresh admission/attempt/owner evidence rather than repeatedly raising caps.

The independent constructor and selected product wiring are implemented. The [corrected five-component acquisition](../plan/evidence/cpp-independent-budget-components-v2-20261008T115038Z/result.json) passes ASan/UBSan, including retained-transaction progress with one worker and two file slots. The first acquisition exposed an old WAL fault fixture assuming one file connection; the revised fixture checks exactly two native cleanup outcomes, exactly one injected checkpoint error, successful native closes, reopened data and integrity. The failed acquisition is retained. This machine reports hardware hint 10, yielding four workers and four file slots. [Fresh ordinary build](../plan/evidence/cpp-independent-budget-product-20261008T115154Z/build-result.json) and [121/1,116/32 correctness gates](../plan/evidence/cpp-independent-budget-product-20261008T115154Z/correctness-result.json) pass. The subsequent calibration and rejection are recorded below; no performance gain was accepted.

The unchanged four-way mixed calibration and independent replay completed with 56,000 valid responses, 1,600 lifecycles and 9,600 revisions. Source/artifact write p95 was 125.177/139.809 ms versus 47.886 ms Node synchronous, ratios 2.614056/2.919634. Other applicable one-round floors passed. The candidate fails the objective; no ten-round score was started. The selected hardware-hint policy and its unused implementation were retired from ordinary source. The independent constructor, minimum two file slots, memory singleton and progress/failure tests remain. Completed instrumented acquisitions compare native attempts, parked waiting, admission and writer ownership for the rejected exact binary and the qualified two-slot reference; they cannot supply scored performance or establish current-source parity.

Evidence: [paired calibration](../plan/evidence/cpp-independent-budget-product-20261008T115154Z/calibration-analysis.json). Earlier scores do not transfer to the restored generation, whose full product performance remains unmeasured.

## Confirmed owning boundary

The selected session creates one database service with an unconditional two-worker budget. File-backed pools now receive an independent explicit two-slot budget; in-memory storage remains one connection. Exact SQL/lease observations show mutation point-query waits overlapping search on both slots for 41–51% of their summed admission intervals. Search accounts for 91% of native CPU in the mixed diagnostic. Native queue wait after acquiring a connection is negligible. No SQL-prefix or route-specific prioritization is selected.

This confirms constrained shared resources, but does not prove more concurrency alone fixes repeated awaited calls or latency tails. Core transaction batching alone also leaves authentication/media/duplicate/editor/result reads outside the transaction.

## Mature design comparison

[libuv's thread pool](https://docs.libuv.org/en/v1.x/threadpool.html) is bounded, shared, defaults to four workers and explicitly trades memory for throughput. This supports a bounded asynchronous execution budget, not proof that four is optimal for SQLite. [Go connection management](https://go.dev/doc/database/manage-connections) distinguishes pooled connections and reserved connections; limits can create semaphore-like waiting/deadlock. VJ must preserve writer/lease authority independently of thread count.

| Option | Benefit hypothesis | Cost/risk | Disposition |
|---|---|---|---|
| Keep fixed two | Small predictable resource footprint | Confirmed concurrent heavy reads consume all slots | Retain exact binary/evidence as baseline |
| Bounded CPU-hint budget | Permits useful concurrent native work on multi-core hosts | More thread stacks/connections, SQLite allocator/I/O contention; may move stalls | First falsifiable ordinary-product candidate |
| General read/batch or reserved-connection API | Reduces repeated admission across dependent reads | New public ownership/error/cancellation contract; can monopolize scarce slots | Consider if resource policy fails; no benchmark-only batch |
| Execute SQL on event-loop owner | Matches synchronous-native continuation behavior | Arbitrary SQL/I/O can block HTTP/cancellation; changes execution contract | Not selected without a broader contract |

## Rejected candidate policy (historical experiment)

Replace the product's unconditional two with one named policy: use the platform's C++ hardware concurrency hint, bound the database worker count to 1–4, and use two when the hint is unavailable. Resolve once at service construction. Four is a conservative candidate cap, not an accepted optimum. The standard hint is not guaranteed to reflect affinity/container quotas; only the measured macOS ARM64 scope is qualified initially, and other targets stay unqualified. No new dependency, environment selector or benchmark path is introduced.

Resolve separate immutable worker and connection budgets. File-backed pools use max(2, workers) slots. The two-slot floor preserves a standalone read while one transaction retains its lease on a single-core host; it does not guarantee progress when arbitrary transactions pin every slot. Connection capacity is per pool, while executor capacity is per service; multiple pools can therefore create more connections than workers. Increasing slots without executor capacity can merely move waits into the native queue. One SQLite writer per pool remains enforced through existing FIFO authority. Private in-memory storage remains one slot. Other native services are unchanged.

## Invariants, lifecycle and failure

One lease has one native executor owner at a time. Begin/standalone writes use fair writer tickets; transactions retain them through acknowledged native retirement. Queue capacity, byte budget, task cancellation, detached publication, shutdown joins and native cleanup keep their existing ownership rules. Worker creation failure must join already-created threads before propagating. No additional SQL, transaction changes, durability changes, result caching, prepared lane or functional reduction is allowed.

## Acceptance and rejection

Test unavailable/single/dual/multi-core hints and bounds. Review constructor ownership and in-memory behavior. Rebuild ordinary ReleaseFast product, run semantic/read/write/fault gates, then the identical 4-writer/12-reader lifecycle workload. Compare all Node floors, per-kind p95, CPU/response, RSS, startup and absolute values. Record actual host hint and policy result. Repeat ten paired rounds only after correctness/calibration. Do not transfer old scores. If write p95 remains above two, or any other floor regresses, report failure and revise the resource/operation-granularity hypothesis; do not increase the cap repeatedly without evidence.

Expected direction is reduced admission obstruction; numerical gain is unknown. Backend benefit is bounded responsiveness under mixed work; agent benefit is explicit reproducible resource policy. Placement is the internal session/runtime execution budget, not a new language feature or application-specific standard-library API. Rust remains unchanged.

## Component evidence

[Component acquisition](../plan/evidence/cpp-database-budget-components-20261008T091658Z/result.json) passed all five selected database service, timeline, SQL registry, writer admission, and native queue tests under the existing AddressSanitizer/UndefinedBehaviorSanitizer build. The service regression explicitly uses one worker and two file connections, begins a transaction, completes a standalone read through the same database before rollback, and verifies both leases become available. The memory variant retains one connection. Hint cases cover unavailable, single-core, intermediate, capped, and maximum unsigned values. This does not establish product or benchmark acceptance.

The policy limits worker threads per service and file connections per pool, not total connections across all opened databases or all processes. It preserves the single pinned transaction case; arbitrary pool exhaustion remains a separate lifecycle design question.

## First ordinary-product result

[Product acquisition](../plan/evidence/cpp-database-budget-product-20261008T091727Z/final-source-check.json) built successfully and passed semantic, read, and write/fault gates. The unchanged mixed workload failed during the first source cohort: a scheduled-post PATCH returned HTTP 500 (`The post could not be validated.`), after 16 completed lifecycles and 1,593 validated responses. The server and client process groups retired. No throughput or latency improvement is accepted; the cohort is incomplete and no ten-round score was started. The additional concurrency exposes a failure that requires native SQL/error attribution before any further resource-policy selection.

The running acquisition wrapper was version 1, whose outer success status is not a gate receipt. Its exact source is retained as `acquire-executed-v1.py`; the corrected future script exits unsuccessfully when any required gate fails. All 975 retained source files were independently authenticated against recorded hashes. Child receipts and unchanged-source verification reject this candidate regardless of wrapper exit.

## Native failure attribution and candidate retirement

[Instrumented reproduction](../plan/evidence/cpp-database-budget-failure-diagnostic-20261008T091937Z/failure-attribution.json) also failed response correctness. Its complete ledger authenticates 3,110 jobs, 25 exact SQL identities and 163 owner acknowledgements with unchanged inputs. One standalone category-association read returned native code 5 (`SQLITE_BUSY`): 111.275 ms worker wall time versus 0.026792 ms worker CPU. Eight transaction begins and eight commits overlapped that interval. This is evidence of native lock waiting, not an expensive query; it does not identify the exact lock holder or prove reader starvation as the exclusive cause. Diagnostic timing is not scored performance evidence.

SQLite's [rollback journal locking contract](https://www.sqlite.org/lockingv3.html) permits readers alongside a RESERVED writer but prevents new readers during PENDING/EXCLUSIVE ownership. Its [busy timeout](https://www.sqlite.org/c3ref/busy_timeout.html) sleeps during contention until its configured budget is consumed. These mechanisms fit the observed low-CPU wait and repeated competing writes. VJ's fair writer queue does not establish fairness between native readers and writers. Increasing concurrency cannot be accepted before this shared admission/lock-wait boundary is understood.

The candidate implementation and tests are retained in the product acquisition's authenticated source snapshot. The ordinary C++ source was restored from the immediate-prechange generation; no Rust code was changed. Next investigation must distinguish prepare-time from step-time contention and native busy sleeps, then compare a general read/write admission protocol with coordinated lock-wait scheduling. Preserve transaction-pinned standalone reads, cancellation, external-writer failure semantics and bounded ownership. Do not substitute longer timeouts, automatic write replay, WAL/durability changes, or route-specific priorities for equivalent acceptance.

## Exact native failure boundary

The [phase-attributed reproduction](../plan/evidence/cpp-native-error-phase-diagnostic-20261008T092703Z/failure-attribution.json) confirms `SQLITE_BUSY` at `sqlite3_step`, not SQL preparation. The failed standalone search spent 114.053 ms in the worker with 0.190250 ms thread CPU; four commit jobs overlapped the interval. All jobs carry a validated optional native-error phase extension, with complete ledger and input identity checks. This cohort failed acquisition correctness and explicitly skipped response/persistence replay; it is diagnostic evidence only.

A reviewed internal `SqliteError` phase enum records prepare, bind, step, release and transaction-control failures without changing public codes/messages or retry behavior. The full timeline and nested window exemplars include `nativeErrorPhaseSchema: 1` and `workerErrorPhase`, where zero means unknown or no error. Component coverage verifies cached and uncached SQL both reach step-time busy against an external exclusive lock, prepare-time syntax rejection, binding rejection and phase reset on success. An earlier test assumption that uncached SQL must fail at prepare was disproved and retained as failed evidence; the connection's schema is already loaded during setup.

SQLite's [step contract](https://www.sqlite.org/c3ref/step.html) permits retry for COMMIT or statements outside explicit transactions; non-COMMIT busy inside an explicit transaction requires rollback. Its [busy callback contract](https://www.sqlite.org/c3ref/busy_handler.html) prohibits modifying or closing the calling connection inside the callback and may bypass the callback to avoid deadlock. A general resumable-operation design must therefore retain exact statement/lease ownership and distinguish transaction failures; it cannot blindly replay SQL or whole business transactions.

The bounded budget was reconstructed solely to locate this boundary, passed ordinary semantic/read/write-fault checks, and was retired again after failed mixed diagnostics. Ordinary source construction remains at the prior two-worker/two-file-slot policy. The phase attribution remains available in C++ for the next root-cause experiment; no latency improvement has been established.

## Fairness mechanism comparison

[Tokio's asynchronous RwLock](https://docs.rs/tokio/latest/tokio/sync/struct.RwLock.html) uses a FIFO queue to order readers and writers and explicitly documents nested-acquisition deadlock. [Go's RWMutex](https://pkg.go.dev/sync#RWMutex) similarly prevents later readers from indefinitely bypassing a waiting writer. The transferable mechanism is explicit queued admission and cancellation-safe ownership, not a transaction-wide exclusive lock applied mechanically to VJ. A transaction can retain its database lease while its caller awaits a standalone read; blocking that read for the transaction's whole lifetime would introduce a wait cycle.

The next candidate must state whether its permit covers a connection lease, one native statement, transaction completion, or the whole transaction. Existing writer tickets cover transaction lifetime, while ordinary read leases do not participate in the same fairness queue. Fair writer handoff alone therefore does not define reader progress. A shared admission design must include already-admitted readers, queued reads, writer retirement, native lock-wait release and close/cancellation, with explicit treatment of externally held locks. Numerical p95 benefit remains unknown until the unchanged product workload passes correctness and ten-round floors.

## Authenticated native-cost comparison

The [two-slot/four-slot comparison](../plan/evidence/cpp-two-slot-cooperative-diagnostic-20261008T120531Z/cost-comparison.json) authenticates qualified input pins, complete service/statement/owner receipts and acquisition PIDs. Both diagnostic source cohorts pass 14,000 valid responses and persistence replay. Each has exactly 61,208 logical jobs with identical operation, SQL, parameter-arity and transaction-context counts; one owner-serviced close has no worker attempt. Timing is instrumented and not a scored benchmark.

| Native diagnostic quantity | Two workers / two slots | Four workers / four slots |
|---|---:|---:|
| Native attempts | 66,328 | 78,001 |
| Jobs that parked | 3,218 | 5,482 |
| Summed parked time | 8,307.684 ms | 23,811.296 ms |
| Writer request to observed grant p95 | 3.894 ms | 19.958 ms |
| Observed grant to lease binding p95 | 1.807 ms | 9.315 ms |
| Single-attempt connection admission p95 | 23.143 ms | 20.530 ms |
| Single-attempt worker queue p95 | 0.011 ms | 0.012 ms |
| Final-attempt result delivery p95 | 0.101 ms | 0.149 ms |
| Managed publication p95 | 0.003 ms | 0.003 ms |

Percentiles use nearest rank. Admission is restricted to single-attempt jobs without write classification; final-attempt delivery excludes earlier parked intervals. Summed parked time spans concurrent jobs and is not wall elapsed time. No percentile sums, exclusive HTTP critical-path attribution, or paired causal estimate are admitted.

Two-slot public post lookups wait 28.799 ms at admission p95; category-association lookups wait 26.186 ms. Their final-attempt delivery is 0.115/0.132 ms and publication 0.003/0.002 ms. Search consumes 20,668.827 ms of the 22,717.289 ms recorded native CPU. These observations support investigation of shared connection admission and repeated dependent lookups; they do not prove that generic queue handoff dominates the HTTP differential or that early publication retirement would solve it. More workers and connections changed multiple variables and increased parking/owner waits in this acquisition; no further cap increase is selected.

The next design must connect request lineage to native job ownership, distinguish connection exhaustion from writer reservation and BUSY handoff, and test a general admission mechanism against the same work. A policy must specify its unit (native statement, lease or transaction), preserve pinned-transaction progress and external-lock failure behavior, and establish cancellation/retirement before calibration. Current retained C++ source passes [five rebuilt sanitizer component gates](../plan/evidence/cpp-two-slot-cooperative-diagnostic-20261008T120531Z/retained-components/result.json); ordinary product performance after policy retirement remains unknown.
