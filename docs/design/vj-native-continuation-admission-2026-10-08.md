# Bounded native continuation admission

Status: implemented candidate; component and ordinary-product correctness gates passed, but single-round mixed-workload performance acceptance failed. Ten-round acceptance has not started. Scope: C++ scheduler/database ownership only. Qualification applies only to the recorded source and binary generation.

## Evidence and owning cause

[Request-associated mixed diagnosis](../plan/evidence/cpp-request-lineage-diagnostic-20261008T122546Z/request-cost-summary.json) finds 2,800 valid mutations and 141 requests at or above instrumented write p95. Those tail requests have median 94.396 ms single-attempt native admission and 0.931 ms native CPU. [Context attribution](../plan/evidence/cpp-request-lineage-diagnostic-20261008T122546Z/wait-context-summary.json) places median 90.167 ms in standalone reads versus 0.088 ms BEGIN and 0.005 ms pinned-transaction admission. These medians are separate and cannot be added. Creation-associated intervals cover a median 99.415% of each tail request window, with no overlapping DB jobs inside these measured mutations. Node differential and exclusive await critical paths remain unproven.

The current DB completion settles its external Task, releases the native lease and acknowledges its old ownership, then calls `dispatch_waiting()` before the HostLoop watcher calls the language pump. Thus older independent native jobs may consume available slots before the awakened continuation can issue its next query. Every dependent standalone query otherwise rejoins admission as a new job. This ordering fits repeated lookup waits but is not causal policy proof. More workers/connections already failed; no further cap increase is selected.

## Mature mechanisms and alternatives

[Go runnext](https://go.dev/src/runtime/proc.go) preserves locality of newly ready work while sharing the existing scheduling time slice; its source explicitly guards against starvation. [Tokio scheduling](https://docs.rs/tokio/latest/tokio/runtime/index.html) bounds repeated LIFO scheduling and carries the cooperative budget across those turns. The transferable principle is bounded continuation preference with inherited fairness limits, not a copied pool size or unbounded priority.

| Candidate | Benefit hypothesis | Ownership and fairness cost | Disposition |
|---|---|---|---|
| Change callback order alone | Gives resumed code a chance before background dispatch | New jobs still lose to older entries when `admit()` scans the entire waiting map | Insufficient as a standalone design |
| Retain the completed physical lease | Avoids reacquisition | Old retirement receipt cannot acknowledge; arbitrary computation/await can hold a slot; cancel/close owners become coupled | Reject |
| One-shot same-pool continuation admission | Reduces repeated unrelated queue waits without holding a connection | Requires exact waiter ownership, bounded bypass and revocation | Selected next falsifiable candidate |
| Classify SQL/HTTP routes or raise caps again | May favor this workload | Special priorities or more contention do not establish a general ownership mechanism | Reject |

## Proposed contract

A successful standalone query may mint one admission credit for the exact direct waiter cohort it wakes. The cohort shares one credit. A direct waiter or newly created child in its current execution chain may consume it on its next matching-pool admission. Awaiting an unrelated existing Task never transfers credit. Shared/multiple-waiter tasks do not mint one credit per waiter. The credit contains no physical lease and uses generation-safe scheduler identities plus revocable service/pool identity; optional diagnostic request keys never affect scheduling.

Credit lifetime is one completion-to-pump episode. No matching call, a task finishing, cancellation, service shutdown, pool close, or an unrelated suspension expires it. Only a successfully granted native admission consumes the credit. A failed/expired preference falls back to the same ordinary queue, without changing errors, deadlines, query replay or cancellation acknowledgement.

Before pumping, complete old statement cleanup and release/retire the old lease generation normally. Preference can acquire only a new lease generation under the pool's existing mutex and state checks. Never transfer the old read-work pin or retirement receipt into a later job. All leases remain owned by their new native job/transaction.

Preference must be bounded relative to the ordinary same-pool queue: its current ordinary head may be bypassed at most once before it is served or leaves the queue. A continuation cannot reset that bound through child creation or another completion. Writer tickets retain FIFO order; a credit cannot bypass writer reservation or the existing BUSY-read cleanup hazard. Pinned transaction operations continue under their existing ownership. Declining preference while a transaction is active must not prevent ordinary standalone reads required by that transaction's caller from progressing.

The scheduler/native-service handshake must defer unrelated admission until the awakened execution episode has had its bounded opportunity. It must not globally pause other pools, retain a slot through user code, or identify eligible work by SQL text, estimated route cost, request IDs or tracing mode.

## Implementation order and acceptance

1. Define the generation-safe credit/cohort state and expose the real external-task waiter cohort at settlement. Establish allocation-failure behavior before changing dispatch order.
2. Implement owner-thread grant/revoke and child propagation with one shared consumption state. Test unknown/stale handles, multiple waiters, unrelated awaits, terminal tasks and cancellation.
3. Replace the completion/pump/admission boundary with explicit bounded ordering. Add deterministic tests where an awakened continuation competes with older queued readers and writers; prove the ordinary head's bypass bound and pinned-transaction progress.
4. Verify native lease generation and old receipt retirement, cleanup failure, service shutdown and pool close. Test the same behavior with observation disabled.
5. Build the ordinary product, pass semantic/response/transaction/fault gates, then run unchanged source/artifact/Node-sync/Node-worker calibration. The candidate must reduce standalone-read admission and write p95 without violating any startup, CPU, memory, throughput or other latency floor.
6. Only passing calibration advances to ten repeated paired rounds. Rejected performance or correctness retires the candidate; do not keep an alternate selector or benchmark path.

Expected affected owners: `typed_slot_interpreter.cpp`, scheduler/native internal headers, `database_task_service.hpp`, and existing pool admission if its fairness ticket state must become explicit. The request-lineage observer remains evidence only. Product benefit is lower backend/automation continuation latency; no VJ language or public standard-library expansion is selected. Quantitative benefit is unknown until equivalent measurement.

## Candidate evaluation and production pump audit

The candidate generation is recorded in [product acquisition](../plan/evidence/cpp-native-continuation-product-20261008T130623Z/build-result.json), with binary SHA-256 `1aefd93278301c46f05e3cf3c0613e198e5b69933c960d5f96d14ba689b82ee3`. Its component acquisition passed 14 sanitizer tests; ordinary-product gates passed 121 semantic checks, 1,116 response checks and 32 write/fault checks. These checks do not establish performance acceptance.

[Uninstrumented calibration](../plan/evidence/cpp-native-continuation-calibration-20261008T130950Z/calibration-analysis.json) reports source write p95 103.14875 ms and artifact write p95 104.06975 ms, versus Node synchronous write p95 48.463709 ms: 2.12837 and 2.14737 respectively. These are the failed applicable floors in this single calibration. Acquisition and replay passing are distinct from threshold acceptance. Do not advance this generation to ten-round acceptance or attribute changes in the Node denominator to an improvement in VJ.

A direct source audit excludes one suspected integration failure: `SessionHostCatalogue::Prepared::prepare_services` passes `owner->pump()` to the database service; the database completion episode invokes that callback synchronously; `SessionHostCatalogue::pump` calls `HttpService::pump`, which calls `vj_cpp_task_scheduler_run` before returning. The inspected production path does not defer the pump or skip it through a reentrancy guard. This establishes the call ordering, not successful credit consumption or preferred admission.

[Fresh candidate diagnostic](../plan/evidence/cpp-native-continuation-diagnostic-20261008T132900Z/wrapper-terminal.json) passed 14,000 validated responses, 400 lifecycles, 2,400 revisions, independent replay and final input identity checks. The [request analysis](../plan/evidence/cpp-native-continuation-diagnostic-20261008T132900Z/request-cost-summary.json) records 2,800 mutations, with server-window write p95 102.885 ms. The 141 requests at or above that threshold have median single-attempt admission union 93.840 ms, native CPU 0.852873 ms and DB interval coverage 99.4905%. Their measured DB intervals do not overlap within each request. [Ownership contexts](../plan/evidence/cpp-native-continuation-diagnostic-20261008T132900Z/wait-context-summary.json) report independent medians of 87.604 ms standalone-read admission, 0.280 ms transaction BEGIN admission and 0.009 ms pinned-transaction admission. Separate medians must not be added. Instrumented server windows are not scored client latencies or Node differential evidence.

The remaining investigation must distinguish actual continuation offers, successful consumption and each rejection reason, then associate admission waits with concurrent pool ownership and worker execution. The current trace does not expose these credit decisions; pump ordering alone cannot prove that the mechanism was exercised. Do not infer connection saturation solely from an admission interval.

An unresolved correctness review item also prevents promotion: the preference policy checks BUSY-read and cleanup status before acquisition, but those worker-visible states may change before `try_acquire` locks the pool. Physical lease safety remains checked under the pool mutex; the stronger promised preference restriction is not yet atomic. Any retained preference must enforce its eligibility at the existing locked pool admission boundary. A status snapshot is insufficient. A failed candidate must not become a permanent alternate production selector.

## Atomic admission revision and diagnostic counter contract

The subsequent C++ revision passes `SqlitePool::Admission::Continuation` through existing accepted-job admission. The same pool mutex now covers writer reservation, BUSY-read and cleanup eligibility checks and lease generation grant. A continuation-only SQLITE_BUSY rejection always retains the waiting request, even if the blocker disappears before a subsequent status snapshot. It declines preference without consuming credit or the ordinary-head fairness reservation; ordinary episode-end admission retries. Ordinary admission semantics are unchanged.

Full-ledger schema 5 service-completion records expose `continuationDecisionSchema: 1` and a nine-element `continuationDecisions` array. The stable index order is: 0 offered, 1 no actual waiter, 2 no matching active credit, 3 pool status blocked, 4 older writer or transaction queued, 5 ordinary-head fairness blocked, 6 native grant rejected, 7 granted and credit consumed, 8 preference exception. Offers and eligibility decisions are separate populations; do not sum them as a single attempt denominator. No-credit counts cover eligible standalone submissions inside completion episodes, not every application query. Pool-blocked aggregates status conditions and does not identify a unique owner. Counter increments occur only with observation enabled and never influence scheduling. Window schema 6 does not expose these counters.

[Atomic component acquisition](../plan/evidence/cpp-continuation-atomic-components-20261008T133232Z/result.json) passed writer-admission and database-service sanitizer regression checks with unchanged source identities. A separate observation-enabled fixture run validated the counter schema and a successful preferred grant. Deliberate fault fixtures can produce incomplete timeline receipts; their executable success is not a claim that every injected-failure ledger is complete. Fresh ordinary-product qualification and workload diagnosis are required for this revision; previous binary scores do not transfer.

## Atomic-generation workload diagnosis

Fresh [product qualification](../plan/evidence/cpp-continuation-atomic-product-20261008T133250Z/acquisition-state.json) passed semantic, response and write/fault gates with binary SHA-256 `a83fa6bcfcaebcf83b1547a78e239ab37456588ba84d1ad5252f3a9bee51da2d`. [Instrumented workload acquisition](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/wrapper-terminal.json) passed 14,000 responses, independent persistence replay and final input identity checks. This generation has not had an uninstrumented four-way calibration or ten-round acceptance.

[Continuation counters](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/continuation-decision-summary.json) show 35,205 offers, 4,694 successful grants, 4,801 no-credit decisions, 5,193 pool-status refusals, 3,692 older-writer/transaction refusals, 2,823 fairness refusals, zero native grant rejections and zero preference exceptions. Actual grants disprove the hypothesis that production never exercises the mechanism. These are aggregate counts and cannot identify which refusal caused a particular slow response.

Instrumented client write p95 remains 102.740792 ms. The [141 tail request windows](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/request-cost-summary.json) have median admission union 94.449 ms, native CPU 0.843373 ms and DB interval coverage 99.4865%. [Context analysis](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/wait-context-summary.json) places standalone-read admission median at 88.875 ms, BEGIN at 0.822 ms and pinned-transaction admission at 0.009 ms, independently. The atomic eligibility fix establishes correctness; it is not evidence that latency improved.

Next causal evidence must associate blocked admission windows with exact concurrent native occupancy and distinguish successful preferred work in slow versus ordinary request chains. Only then compare one-shot preference with a shared bounded native execution-turn design. Preserve writer FIFO, revocation, cancellation acknowledgement and ordinary-head progress; do not increase bypass counts or pool caps without a justified general execution budget.

## Fresh uninstrumented atomic-generation calibration

[Four-way calibration](../plan/evidence/cpp-continuation-atomic-calibration-20261008T133912Z/calibration-analysis.json) and independent replay completed with unchanged execution inputs. Source write p95 is 109.312667 ms, artifact write p95 111.647083 ms and Node synchronous write p95 54.316125 ms. Ratios are 2.012527 and 2.055505, both failing the independent write floor. All other applicable measured floors passed this one calibration, but ten-round stability remains unproven. VJ absolute write latency did not improve relative to the earlier generation's 103/104 ms calibration; denominator changes do not establish a performance gain. This generation does not advance to ten-round acceptance.

The [bounded native execution-turn candidate](vj-bounded-native-execution-turn-2026-10-08.md) records the next design comparison. The [reviewed worker overlap analysis](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/native-overlap-summary.json) narrows the investigation to dependent admission competing with simultaneous native work, while explicitly leaving physical lease occupancy and exclusive causal attribution unresolved.
