# Bounded native execution turns

Status: implemented candidate; sanitizer and ordinary-product correctness gates passed, but uninstrumented mixed-workload calibration failed. Ten-round acceptance has not started. Scope: C++ database service and scheduler. No Rust changes, public API expansion or workload changes are proposed.

## Measured problem and uncertainty

The atomic continuation generation passed ordinary-product correctness gates but has no new uninstrumented calibration. Its instrumented mixed workload retained write p95 of 102.740792 ms. Actual successful preferred admissions number 4,694; the production mechanism is exercised.

[Worker-overlap evidence](../plan/evidence/cpp-continuation-atomic-diagnostic-20261008T133358Z/native-overlap-summary.json) associates 141 tail mutation windows with their standalone, single-attempt admission intervals. Across 12,319.517 ms of those waits, 58.0446% overlaps two measured workers, 33.0427% one measured worker and 8.9127% no measured worker. Independently, 76.4771% overlaps a GET request's native execution. GET overlap is a subset of occupancy, not another partition. These figures exclude multi-attempt/classification execution, idle transaction leases and cleanup. They establish simultaneous native work, not physical lease saturation, a Node differential or exclusive causal attribution.

The request chain repeatedly submits dependent queries. One-shot preference gives one query a chance but loses continuity at the following native suspension. Each subsequent query can encounter independent long-running work again. A shared execution turn is a falsifiable alternative; current evidence does not prove it will pass the latency floor.

## Mature mechanisms

[Go's `runqput` and `runqget`](https://go.dev/src/runtime/proc.go) favor a newly ready goroutine while inheriting the current scheduling time slice. Their source explicitly disables this preference when the preemption mechanism needed to prevent starvation is unavailable. The relevant idea is shared budget across a continuation chain.

[Tokio runtime scheduling](https://docs.rs/tokio/latest/tokio/runtime/index.html) keeps the cooperative budget across LIFO scheduling and temporarily disables consecutive LIFO reuse. Its locality optimization has a separate fairness mechanism. VJ cannot copy its poll budget directly: an SQLite execution is not an interruptible language task poll.

## Alternatives and disposition

| Mechanism | Expected effect | Cost and evidence limit | Disposition |
|---|---|---|---|
| Existing one-shot preference | One dependent query may avoid requeueing | Actual grants did not remove the observed tail waiting | Reject as sufficient solution; retain only until replacement gates pass |
| More workers or connections | More simultaneous database work | Earlier candidates failed; extra contention and resource use | No further cap tuning |
| Hold a physical lease through user continuations | Preserves connection locality | Couples old retirement to arbitrary user computation and unrelated awaits | Reject |
| Shared bounded execution turn | Several dependent native calls share one locality opportunity | Must bound queue displacement across asynchronous completions without retaining a lease | Next candidate requiring explicit fairness and lifecycle tests |
| Replay or interrupt an expensive SQLite query | Could shorten a worker turn | Statement replay changes lifecycle and cannot preserve arbitrary query semantics | Reject |

## Required contract before implementation

1. A turn is owner-thread scheduling state identified by its service and actual pool. It holds no physical connection, statement or GC root. Scheduler handles retain their generation checks.
2. A successful preferred admission may attach the turn to its accepted native job. Only that job's successful completion can offer the remaining turn to its actual waiter cohort. Children and multiple waiters share one grant state; they do not multiply budgets.
3. Unlike the current episode-local credit, an accepted matching native operation can carry the turn across its own suspension. An unrelated existing await, failed operation, cancellation, service shutdown, pool close or expired budget revokes it. An ordinary queue fallback ends this continuity opportunity.
4. Budget is shared and never reset at a child spawn or native completion. Define both a monotonic deadline and accounting for admitted native execution before choosing the initial quantum. The choice must be documented as a candidate parameter, not tuned against benchmark scores.
5. The ordinary queue head displaced by a turn records that exact turn as its fairness debt. Only that same live turn may continue displacing it within the original budget. Another completion must not mint a fresh turn that bypasses the same head again. Once the turn expires or finishes, the head has priority until it is admitted or leaves the queue.
6. Writer FIFO and the current earlier-writer/transaction rule remain intact. BUSY-read, cleanup and writer-reservation preference eligibility are checked atomically at the existing pool admission boundary. A rejected optional grant cannot become a user-visible failure.
7. A native query already executing may finish after the budget expires; do not replay or interrupt it. The overrun is limited to that already admitted operation. Its next continuation returns to ordinary scheduling. Publish this limitation; a wall-time deadline does not preempt SQLite.
8. Do not reserve a spare connection while awaiting user computation. Each accepted job owns a new lease generation and completes normal retirement. The turn survives only as scheduling metadata.
9. Decisions never inspect SQL text, HTTP route, request identity or observation state. Background and mutation chains use the same contract. Traces explain decisions and do not control them.

## Failure modes and acceptance

Before implementation, resolve the fairness-debt transition when the ordinary head cancels, a new head appears, the turn's issuer retires, allocation fails or one waiter consumes the turn before another. Specify whether a completion with no remaining waiter ends debt immediately. A consumed grant must not leave permanent priority state rooted in a closed pool.

Deterministic tests must cover a three-query dependent chain competing with an older reader, expiration before the next grant, an already admitted long query overrunning the deadline, competing cohorts, child creation, unrelated awaits, pool close, cancellation and earlier queued or pinned transaction work. Tests must prove ordinary-head progress and unchanged lease retirement, not only successful preferred ordering.

Associate preference decisions with jobs and actual request windows before attributing this policy to the measured tail. Then pass sanitizer/component and ordinary semantic/response/persistence/fault gates. Run fresh uninstrumented source/artifact/Node-sync/Node-worker calibration; a diagnostic-only improvement does not qualify. Advance to ten rounds only when every applicable floor passes. Retire the one-shot owner when its replacement passes required gates; do not add a permanent alternate selector.

Backend and automation benefit is reduced repeated admission waiting for general dependent I/O chains. Complexity belongs to internal scheduler/native-service ownership, not language syntax or the public standard library. Expected quantitative benefit remains unknown.

## Selected admission-turn state machine

The candidate changes database admission, not scheduler FIFO order. Its initial fixed quantum is 10 ms from the first accepted preferred grant, with a second 10 ms cumulative native wall-occupancy bound. Both bounds are inherited unchanged. Go's verified `forcePreemptNS` supplies a general fairness starting point; VJ does not gain SQLite preemption. No workload-specific tuning or configurable benchmark selector is added.

States are ready, in flight and revoked/expired. A ready matching turn can claim one accepted standalone query only after worker queue acceptance. All direct waiters and newly spawned children share that same claim. Workers return detached wall duration only; the owner charges every native attempt, including BUSY retries or classification, against the shared budget. The actual job keeps the in-flight turn across its native suspension. Successful standalone read completion releases the claim and reoffers the same turn only if both bounds remain; otherwise it expires without minting a replacement. A classified write revokes the turn and follows ordinary writer admission. Operation/queue failure, cancellation, shutdown and close revoke; no already executing query is interrupted.

Only standalone read/query chains receive preferred admission. Existing write classification and earlier-writer/transaction gates remain. The measured dominant cost is standalone-read admission, not BEGIN or pinned transaction admission, so this is the selected scope of the candidate. Actual writes keep FIFO. No SQL or HTTP route identifies eligibility.

Fairness debt stores the ordinary head's job ID and a weak reference to the exact turn. Before a successful bypass, reserve map storage without changing debt. Commit debt only after native acceptance. The same ready live turn may continue bypassing that head within its original budget; any different or expired turn is denied until the head is served or leaves. A changed head starts a new fairness opportunity without renewing an existing turn's budget. Expired turns and cohorts with no remaining waiter release strong scheduling references; their debt still blocks fresh turns for the same unserved head. Closed resource keys are weak and pruned. No debt holds a connection or service alive.

An unrelated await clears only that branch's scheduler reference; it does not revoke another already spawned child's legitimate in-flight claim. Failure/cancellation revocation is turn-wide. Successful terminal tasks forward remaining state to their actual waiters and then clear their own reference. At completion-episode exit, unclaimed ready turns expire; in-flight turns remain owned only by their accepted job and legitimate cohort references. A ready turn that cannot obtain preferred admission expires before ordinary retry.

## Implementation evidence

The one-shot credit owner has been replaced by `NativeAdmissionTurn` and turn-aware fairness debt. Job-carried ownership, monotonic deadline, cumulative detached worker occupancy, shared in-flight claims, ordinary-fallback rollback and resource-specific close revocation are implemented. This is one product owner; no alternate strategy selector was added.

[Component gates](../plan/evidence/cpp-bounded-admission-components-v2-20261008T135010Z/result.json) passed 14 sanitizer checks after a fresh build, with unchanged source pins. Deterministic tests cover budget inheritance, claim serialization, deadline and occupancy exhaustion, same-head rival rejection, changed-head admission, unclaimed expiration, multiple waiters, unrelated awaits, a three-query chain ahead of an older reader, ordinary progress after exhaustion, older transaction operations, nullable failure revocation and close during an accepted preferred query. A worker test verifies budget accounting with observation disabled. Source review reported no remaining actionable findings. These are component and review results, not a performance qualification.

## Ordinary-product qualification and rejected calibration

[Product qualification](../plan/evidence/cpp-bounded-admission-product-20261008T135037Z/acquisition-state.json) passed 121 semantic checks, 1,116 validated responses and 32 write/fault cases, with unchanged source identities. Binary SHA-256 is `5bb7897fd1a8b3028075dc959b38261a572d0b744eefc31bba6f7ef802a9c532`. Correctness qualification does not establish the performance floor.

[Uninstrumented four-way calibration](../plan/evidence/cpp-bounded-admission-calibration-20261008T135143Z/calibration-analysis.json) and independent replay completed. Source write p95 is 117.868375 ms, artifact write p95 102.307417 ms and Node synchronous write p95 46.895667 ms: ratios 2.513417 and 2.181596. Both independent write floors fail. All other applicable measured floors passed this single calibration; repeated stability is unknown. Source launch-to-validated-health is 96.451792 ms and artifact 48.711625 ms versus Node synchronous 77.207417 ms, with the previously documented evidence-I/O scope. VJ source/artifact CPU is 2.096319/1.855454 ms per valid response versus Node synchronous 1.628496 ms. Do not claim an overall gain or promote this candidate.

The proposed hypothesis that shared admission continuity would suffice is not supported by these results. Keep the 10 ms budget fixed during causal investigation; raising it to match the workload would evade the design's falsification. Aggregate grant counts cannot determine whether mutation chains inherited the turn, exhausted it, declined it for fairness, or lost eligibility before the next native submission.

The next required evidence is a per-job observation of offered turn identity, preferred admission outcome and remaining-budget/revocation state joined to existing creation-associated request windows. It must distinguish absent scheduler state from an expired or in-flight shared turn. Scheduling must never read the observation identity. Correlate this with exact existing worker windows before deciding whether the owner defect is budget lifetime, ordinary runnable ordering, or concurrent native occupancy. Do not repeat aggregate-only diagnosis or tune pool limits. This candidate remains unqualified investigation state, not an accepted replacement or a permanent alternate production route.

## Per-job observations and the next owning-boundary revision

[Observation-product qualification](../plan/evidence/cpp-admission-observation-product-v2-20261008T140415Z/acquisition-state.json) passed semantic, response and write/fault gates with unchanged source pins. Its binary SHA-256 is `3430b37adf4607e3c2a1c4c6d184e69030ff08c0e8f78ccb0a782b87ea6eaf0c`. The observation change is not a scheduling improvement and has no new uninstrumented performance qualification.

[Fresh diagnosis](../plan/evidence/cpp-admission-observation-diagnostic-20261008T140551Z/wrapper-terminal.json) passed 14,000 responses and independent persistence replay. [Turn analysis](../plan/evidence/cpp-admission-observation-diagnostic-20261008T140551Z/turn-observation-summary.json) reconciles 6,754 grants and 2,480 turns with multiple grants. Production continuity across reads is established.

Within the 141 tail mutation windows, 254 standalone single-attempt reads have no inherited turn inside a completion episode. Their summed admission wait is 5,297.942 ms, approximately 42.5% of the measured standalone admission wait in this cohort. The temporal preceding DB completion is ordinary execute (operation 49) in 128 cases and commit (operation 56) in 126 cases. All 128 preceding execute jobs had a ready turn at their own submission, while all 126 commit jobs had no turn. This is creation-associated temporal evidence, not a proved exclusive await graph or a Node differential.

Source inspection explains the mechanism: the current preference filters writer and transaction operations; completion offers are restricted to standalone reads. Consequently a ready turn is not retained through an ordinary write, and the transaction chain does not carry it to commit. The read-only scope is a design restriction, not a correctness requirement for scheduling metadata. Separate write FIFO and physical lease ownership can remain intact while metadata follows successful native operations. This is the selected next hypothesis; performance benefit remains unproven.

### Proposed metadata-continuity contract

- Keep preferred connection admission limited to standalone reads and preserve every existing writer FIFO, older-transaction, BUSY-read and cleanup gate. Keep the fixed 10 ms deadline and native occupancy budget; do not enlarge them.
- A matching ordinary write or pinned transaction operation may reserve the shared turn as metadata after its language Task is admitted. This pending reservation serializes cohort consumers but changes no native queue position, worker count, connection limit or lease ownership. It never holds an extra connection.
- Pending metadata remains owned by that accepted job. When ordinary FIFO dispatch accepts its native work, commit the native claim and start the budget if this turn has never admitted native work; an already-started deadline is inherited. If it expires while waiting, discard the metadata and run the operation ordinarily. Another cohort branch cannot claim that same pending turn.
- Charge all native attempts/classification to the owner-thread budget. Successful matching write, BEGIN, pinned query/execute, commit or rollback completion may offer the same remaining turn to its actual waiter cohort after result/capability construction succeeds. A query's existing classified-write stage stays on normal writer FIFO and cannot renew the turn.
- Fresh turns continue to originate only from successful standalone read completion. This revision carries an existing turn through writes; it does not mint write-specific priority, transfer a physical lease into user code or reclassify SQL by text.
- Queue failure, worker error (including nullable failure), failed publication, cancellation, close and shutdown revoke. Close uses actual issuer/resource identity for both pending and in-flight turns. Ordinary read fallback ends that opportunity as before.
- Completing a pending or unrelated job cannot release another job's claim. Fairness debt still records the exact turn and ordinary head, and changes only on successful preferred read admission. Ordinary native dispatch does not mutate that debt.

Before replacing the read-only owner, add a real read-write-read competition test: an older reader must run before the write under ordinary FIFO, then the carried turn may let the post-write read use its remaining bounded opportunity before a later reader. Also test expiration while waiting for ordinary write admission, pinned transaction/commit propagation, nullable write failure, classified writes, multiple consumers and close/cancellation. Re-run component and ordinary-product gates, followed by fresh unchanged four-way calibration. No ten-round acceptance starts until every calibration floor passes.

### Full-ledger observation contract

Only full-ledger schema 5 exposes `admissionObservationSchema: 1`; window schema 6 does not carry these fields. Turn IDs name the successful standalone-read creating job in the same service epoch. `admissionEpisode` records the completion-episode state at submit. Admission/completion phase values are 0 absent, 1 ready, 2 in flight, 3 budget expired, 4 explicitly revoked and 5 issuer/resource expired. Remaining deadline and occupancy values are in nanoseconds, bounded by the unchanged 10 ms quantum. Completion phase is sampled before successful reoffer; it is not a final publication outcome.

Admission decisions are 0 not attempted, 3 no matching usable credit, 4 pool status blocked, 5 older writer/transaction queued, 6 fairness debt blocked, 7 native grant rejected, 8 granted and 9 exception for a retained job. Values 1 and 2 are not admission outcomes. An entry phase is sampled before its later decision, so a ready snapshot does not prove the deadline still exists at grant time. `offeredTurnId` records an actual successful waiter-cohort offer. Diagnostic IDs and phases never select work. A future pending-metadata state must version this observation contract rather than silently reinterpret a phase.

### Selected pending reservation and atomic settlement details

Use explicit `Ready -> Pending(job ID) -> InFlight(job ID) -> Ready/Revoked` transitions on the owner thread. The claimant is the actual service job ID, independent of optional observation IDs. A different job cannot accept, charge or complete that claim. Pending reservations are held by `Job::pending_turn`; committed native claims are held by `Job::turn`. Neither field changes ordinary queue order or lease ownership.

Bound pending admission by a fixed 10 ms deadline from reservation, capped by an already-started turn deadline. Native queue acceptance starts the existing 10 ms native turn deadline only if it has never started. This introduces no renewable grace period: after native acceptance every later reservation inherits the original turn deadline. Expired pending metadata is discarded while its operation continues under ordinary FIFO. No timer is needed merely to expire optional metadata; its eligibility is checked before native acceptance, and close/cancellation/failure revoke immediately.

Construct the result/capability before staging any reoffer. Replace the separate preoffer-then-settle product handshake with one authoritative scheduler settlement helper that validates the task/value before installing an optional turn and waking its actual waiters. Keep the C ABI settlement entry point on that same helper without a turn; no duplicated settlement implementation or permanent adapter. If settlement or allocation fails, revoke the offered turn. Episode guards expire ready unclaimed turns and preserve only job-owned pending/in-flight claims.

For BEGIN and pinned operations, existing transaction capability and lease owners are restored before the pump executes resumed language code. COMMIT/ROLLBACK continue normal transaction retirement; only scheduling metadata may reach the actual waiter, never a dead transaction's lease. Classified-write work retains one already-accepted operation's claim across its existing FIFO writer stage and charges all attempts; it never receives an extra queue bypass or budget reset. DbOpen and DbClose cannot carry a turn into another resource.

Add observation schema 2 with phase 6 for pending reservation, retaining previous numeric phase meanings. This is diagnostic versioning only.

## Write-boundary implementation candidate

The subsequent C++ revision adds a job-keyed pending claim and commits it only after normal native queue acceptance. An unstarted pending claim has its own fixed 10 ms admission bound; later claims inherit the original native deadline. Worker accounting and completion validate the same actual Job identity. The shared scheduler settlement implementation validates the task and result before installing optional metadata, then wakes its actual waiter cohort; the separate preoffer API has been removed. The existing C ABI uses that same authoritative implementation without a turn.

Scheduling preference remains restricted to standalone reads. Successful ordinary writes and transaction operations only carry existing metadata; they do not change FIFO order, writer tickets or connection ownership. Fresh turn creation remains restricted to successful standalone reads. The existing classified-write stage preserves the one already accepted operation's claim through ordinary writer admission and charges all attempts.

[Component evidence](../plan/evidence/cpp-write-continuity-components-20261008T143613Z/result.json) passed 14 sanitizer gates with unchanged source pins. A real read-write-read test proves an older reader runs before ordinary UPDATE, then its carried post-write read precedes a later reader and returns the updated integer 2. The close-during-pending-write fixture verifies revocation. Unit tests prove pending deadline expiry, inherited native deadline, wrong-job claim rejection without revoking the valid claimant, matching completion, multiple waiters, unrelated awaits and atomic settlement on invalid/expired handles. These results do not qualify performance. Ordinary-product transaction and persistence gates remain required for the exact new binary.

## Write-continuity product evaluation

[Fresh ordinary-product qualification](../plan/evidence/cpp-write-continuity-product-20261008T143955Z/acquisition-state.json) passed 121 semantic checks, 1,116 response checks and 32 write/fault cases with unchanged source pins. Binary SHA-256 is `5ea2bcc67278a5d0c8d999018b48f054b01d16bc6c44f5edd48529d3ef0bc11f`. Only the recorded native-baseline product is requalified; no result transfers to the other four strategies.

[Uninstrumented four-way calibration](../plan/evidence/cpp-write-continuity-calibration-20261008T144151Z/calibration-analysis.json) and independent replay completed. Source/artifact write p95 is 102.056/102.706583 ms versus Node synchronous 47.444375 ms: ratios 2.151066/2.164779, both failing. Other applicable measured floors passed this one calibration. Startup combined validated-health capture is 51.38775/49.249583 ms versus Node synchronous 98.608875 ms; CPU per valid response is 1.817497/1.817613 ms versus 1.675660 ms. These single-round results do not establish stability or an overall gain. No ten-round acceptance starts.

[Fresh instrumented diagnosis](../plan/evidence/cpp-write-continuity-diagnostic-20261008T144443Z/wrapper-terminal.json) passed 14,000 responses and independent persistence replay. [Per-job analysis](../plan/evidence/cpp-write-continuity-diagnostic-20261008T144443Z/turn-observation-summary.json) counts 663 no-credit decisions versus the preceding diagnosis's 4,801, while preferred grants are 6,732. This demonstrates metadata continuity is exercised; it does not establish latency acceptance. The current 141 tail request windows have 347 ready/pool-blocked standalone reads with 6,228.901 ms summed admission waits, about 49.9% of the selected 12,481.581 ms standalone wait population. This is a wait distribution, not a request-latency fraction.

A further 128 missing-turn reads temporally follow an expired carried turn, with 2,431.698 ms summed wait. These are temporal creation-lineage observations, not exclusive await paths. [Worker overlap](../plan/evidence/cpp-write-continuity-diagnostic-20261008T144443Z/native-overlap-summary.json) places 53.9953% of selected standalone wait time alongside two measured workers and 72.6617% alongside a GET worker, with the documented exclusions and non-additive subsets. Native connection saturation remains unproven.

Next investigate the actual pool-blocked conditions: zero available slots, writer reservation, BUSY-read handoff and cleanup must be distinguished at the observed admission boundary. A ready budget rejected by pool state is not repaired by extending that budget. Keep the fixed quantum and caps while identifying whether physical native occupancy, cleanup ownership, or reservation policy causes the remaining largest confirmed wait category. Preserve failed and successful acquisitions; do not promote the candidate or retain a second product selector.

## Pool safety scope revision: parked reads and healthy slots

The observation-only generation `cpp-pool-rejection-product-20261008T145155Z`
passed the product correctness gates. Its mixed-source diagnostic acquisition
`cpp-pool-rejection-diagnostic-20261008T145922Z` validated 14,000 responses and
persistence with unchanged input identities. This acquisition is instrumented,
not a scored Node comparison.

Among 344 single-attempt, unclassified standalone reads created within the 141
write tail windows, Ready-at-submit operations later rejected by pool status
accumulated 6,109.880 ms of admission wait. Of these, 270 had only the parked-read
handoff flag, one available slot, one leased slot, and no cleanup pending; their
summed wait was 4,501.718 ms. Another 22 had both handoff and writer reservation.
The remaining 52 had writer reservation alone. These snapshots do not prove
atomic acquisition availability or attribute exclusive critical-path time.

The current continuation admission makes a parked read or cleanup on any slot a
pool-wide read barrier. Ordinary read admission already selects another healthy
slot when no writer reservation exists. The retained statement, lease generation,
and cleanup ownership belong to the occupied slot. A writer handoff barrier
prevents successive writers from bypassing a parked read; it does not require
independent reads to stop using healthy connections. SQLite remains responsible
for database locking, and a newly admitted read can itself return BUSY through
the existing retained-frame path. See the official [WAL concurrency and BUSY
rules](https://www.sqlite.org/wal.html). This design does not assume all databases
use WAL or that read admission guarantees immediate query completion.

Selected candidate: continuation admission rejects closing and any writer
reservation, then uses the same healthy-slot selection as ordinary reads.
Per-slot rollback, cleanup, pending statements, and lease generations remain
excluded by `acquire_locked`. Remove the duplicate global read-handoff and
cleanup veto from the service's optional precheck and pool's atomic admission.
The pool mutex remains the authoritative admission boundary. Older queued
writers/transactions, bounded turn consumption, fairness debt, worker limits,
connection limits, cancellation, and transaction ownership remain enforced.
No SQL or route classification is added.

Alternatives rejected: increasing budgets or pool size does not repair the
inconsistent hazard scope; allowing writer reservation bypass would weaken the
writer guarantee; discarding the parked frame would change error and retry
semantics. Expected benefit is fewer read admission stalls in write lifecycles,
not a quantified latency improvement until an unchanged calibration succeeds.

Acceptance requires a real parked read with a healthy second slot admitting a
continuation without transferring the retained frame, writer reservation still
blocking continuations, semantic and lifecycle gates, and fresh equivalent
source/artifact/Node measurements. Ten successful rounds remain required.

### Slot-scoped candidate evaluation

The candidate passed the exact fourteen selected component tests (the retained
CTest output was independently checked for every expected passing test), full
static-validation gates, read responses, and write/fault product gates. Product
identity: `12595395a741b38e5afbce0b2f5ec3f4eed2fd228ea25da4ff97d0e5911fd63f`.

The unchanged four-way calibration and independent persistence replay in
`cpp-slot-scoped-read-calibration-20261008T150341Z` completed with unchanged
inputs. Source write p95 was 106.400083 ms; artifact write p95 was 106.833833 ms;
Node synchronous write p95 was 53.165583 ms; Node worker write p95 was
114.728583 ms. Against Node synchronous mode the VJ ratios were 2.001296 and
2.009455, both failing the independent write threshold. All other applicable
single-calibration floors passed. Ten-round acceptance has not begun.

This corrects admission hazard scope but does not establish performance benefit:
VJ absolute write latency did not decline compared with the preceding separate
calibration. The improved ratio reflects a changed Node observation and cannot
be called a VJ speedup. Next obtain the corrected owner's admission distribution
to distinguish remaining writer-reservation, fairness, expired-turn, and initial
read waits. Do not increase budgets or weaken transaction guarantees based on
this near-threshold result.

The corrected-owner diagnostic `cpp-slot-scoped-read-diagnostic-20261008T150606Z`
passed 14,000 responses and persistence replay with unchanged inputs. Among its
141 creation-associated write tail windows, the selected Ready/PoolBlocked read
population fell to 63 jobs with 1,627.092 ms summed admission wait; every remaining
snapshot included writer reservation. Ready/granted reads numbered 336 with
0.140 ms summed admission wait. The largest observed selected wait category is
now NoCredit/None: 187 jobs and 4,910.374 ms; initial reads outside continuation
episodes contributed 2,768.822 ms. These are separate instrumented acquisitions
with independently selected tails, not matched per-request improvement evidence.
The global handoff-only veto is absent in the corrected observation population,
but end-to-end calibration still fails. Next distinguish loss/expiry of execution
turns from initial FIFO waiting and actual native execution occupancy. Do not
weaken writer admission merely because its remaining snapshots contain free
slots; those slots include an explicit writer reservation guarantee.

## Remaining root cause: native writer lock waits

The frozen workload uses `rollback-full` with `journal=delete`, synchronous=2,
and two pooled connections, as recorded by both ordinary connection opens. WAL
concurrency is not applicable to this acquisition. In the corrected-owner tail,
157 selected NoCredit reads temporally followed expired carried turns. Among
these, 149 followed Execute or Commit completions with both deadline and
occupancy exhausted. Those predecessor observations totaled about 1,813 ms native wall
occupancy versus about 43 ms native CPU; a shared predecessor may be counted
more than once, so these are not unique-operation totals. Temporal predecessors are not proved
await edges, and this difference alone does not separate lock sleeps from I/O.

To separate these, `cpp-native-wait-sample-20261008T150920Z` reran the unchanged
instrumented source workload and sampled the verified live product PID for ten
seconds at a one-millisecond interval. The acquisition validated 14,000 responses
and persistence, with unchanged inputs. Four disjoint native writer stack
branches show 943/977 and 1003/1053 control observations, and 556/620 and 452/522
Execute observations in `sqliteDefaultBusyCallback` / `unixSleep`; the control
branches enter through `vdbeCommit`. These are statistical stack observations,
not call counts, CPU fractions, exclusive HTTP latency, or a Node comparison.
Controller provenance was sealed after acquisition, not included in its pre-run
workload pins; the successful receipts and raw stack remain retained, and failure
handling limitations are recorded before reuse.

SQLite rollback commits need exclusive access after readers release shared
locks. Its PENDING lock prevents later readers from starving a committing
writer: [locking design](https://www.sqlite.org/lockingv3.html) and
[atomic commit](https://www.sqlite.org/atomiccommit.html). The VJ pool currently
allows a bound writer to enter native execution while another pooled connection
runs a read. SQLite then waits inside a worker using its native busy timeout.
The worker/connection occupancy budget correctly observes that occupied worker;
it is not a CPU budget and must not simply ignore the wait. Native waiting also
exhausts the carried turn, causing later lifecycle reads to enter ordinary FIFO.
Changing the turn quantum does not resolve this contention boundary.

Compare two designs before implementation:

1. Pool-owned write execution admission. Publish a writer execution intent under
   the pool mutex; prevent new conflicting read leases; let existing readers
   complete on their current owners; submit the write only after incompatible
   pooled read owners retire. Keep the pending writer's connection/transaction
   owner, cancellation, and FIFO ticket stable. Closing and cancellation release
   intent through the owning lifetime. This targets avoidable internal lock
   sleeps; SQLite retains responsibility for external-process conflicts and
   actual commit/durability. The storage contract determines conflict scope:
   rollback-exclusive writes require reader drainage, while WAL must not inherit
   that blanket rule. No route or SQL text priority is permitted.
2. Retained asynchronous writer operations. Return BUSY without sleeping, retain
   exact prepared statement and transaction state, and retry only the same
   permitted SQLite operation within its timeout. This requires explicit rules
   for autocommit DML, Commit, in-transaction failure/rollback, partial RETURNING,
   result publication, and cleanup. Re-running SQL text or rebuilding statements
   after partial effects is not acceptable.

The first design has the smaller state-space for internal same-pool contention;
its writer-intent cancellation, reader ownership, admission races, and compatibility
with already pinned transactions need an architecture review. The second remains
a fallback if pool coordination cannot cover the actual owner boundaries safely.
Both require forced-contention component tests followed by fresh full product
qualification and equivalent calibration. No performance acceptance is claimed.

### Reviewed writer-intent ownership contract and component foundation

Live-source review confirmed that `DbBegin` already takes the pool's FIFO writer
ticket and transfers its retirement owner into the transaction capability. The
ticket remains alive through native lease cleanup acknowledgement. A single
actual pool therefore admits only one transaction writer capability; adding a
second transaction writer-permit system would duplicate an existing owner.
Standalone reads during user awaits remain legitimate and must stay enabled
until a concrete conflicting write execution intent is published.

The component foundation now replaces the overloaded `busy_read`/`read_polling`
flags with `Idle`, `Polling`, `PollingHandoff`, `ParkedWithoutLock`, and
`RetiringHazard`. PollingHandoff preserves the pre-existing parked-reader handoff
while its exact frame retries. Only a normal zero-row autocommit BUSY result
becomes ParkedWithoutLock. An exceptional owned-frame exit stays a hazard until
native cleanup. This distinction does not yet alter product scheduling.

`SqlitePool::ExecutionIntent` is a pool-owned RAII permission tied to its live FIFO
WriterTicket and, once bound, the exact slot/generation. Intent allocation happens
before FIFO ownership changes. The ticket must outlive the intent. Intent
publication, reader admission, readiness and read-start transitions share the
pool mutex. Readiness excludes the writer's own bound lease and waits for other
native query polls or exceptional cleanup hazards; merely holding an idle lease
or a zero-row BUSY frame does not imply a shared lock. Once Ready, old non-writer
query frames park before native stepping, while new conflicting leases are
rejected for retry. Synchronous query entry points use the same publication gate,
so a previously acquired lease cannot bypass readiness.

The gate is selected by the immutable, verified effective journal mode (`delete`
or `persist`), not SQL text or route identity. WAL/memory do not receive the
rollback reader barrier. Existing authorizer rules reject application PRAGMA
changes, so the opened storage contract cannot silently change journal mode.
Intent destruction releases the gate; FIFO writer ownership is separately
retained until its existing retirement acknowledgement. Native effects are never
replayed or reset by the intent primitive.

Component coverage includes all three query entry points starting before an
intent, spare-slot admission after publication, an idle retained lease after query
completion, a normal external-lock BUSY frame retaining its lease/statement,
exceptional allocation cleanup, FIFO ticket precedence, allocation before
ownership mutation, Close observation, and DELETE/PERSIST/WAL mode differences.
The current primitive remains unconnected to DatabaseTaskService; these tests do
not establish product migration or performance improvement.

Product integration must retain intent in the existing retirement owner, request
ordinary write intent before worker acceptance, reuse the pinned transaction's
same ticket for COMMIT, and leave deferred BEGIN and ROLLBACK free of the drain
barrier. Classification must remain before effects for standalone write Query.
Already leased Query requests must park before preparation when the gate is
Ready, then resume the same owned frame if one exists. Cancellation before worker
acceptance releases pending intent through retirement; accepted native work keeps
its owner through completion and cleanup acknowledgement. Service waiters must
wake on native read completion/retirement and must not hold a worker while
Draining. Full product gates and fresh calibration remain pending.

### Product integration candidate

The primitive is now wired into the single existing DatabaseTaskService path.
Ordinary Execute and the pre-effect classified standalone write Query publish
intent using their existing retirement writer ticket before acquiring/submitting
native work. COMMIT uses the transaction's already retained ticket and polls
intent before moving its pinned lease to the worker. BEGIN, ROLLBACK, and ordinary
in-transaction work retain their existing contract. Intent is a member of the
existing retirement owner and is destroyed before the writer ticket, only after
native lease retirement acknowledgement. The separate status flag
`writer_execution_pending` keeps transient read rejection retryable while an
intent awaits cleanup; it does not change the FIFO reservation algorithm.

A review found and corrected a preparation race: checking read admission and
then starting prepare separately allowed intent readiness between those actions.
`Lease::start_query` now shares the atomic publication gate with the synchronous
and retained-frame query APIs. If blocked before prepare, it returns an explicit
admission-wait result; the worker parks the original request and exact lease,
without a SQL frame or effects to replay. A prepared retained frame uses the same
atomic gate at step time. Existing configured read wait bounds remain in force.

The targeted connection-pool, worker-queue, and database-service tests passed.
A fresh fourteen-component acquisition and ordinary product qualification are
running for this integration generation. These are pending evidence; no new
performance result or acceptance is established yet. The preceding measured
2.001296/2.009455 write ratios belong to the slot-scoped generation, not this
unmeasured candidate.

### Real-workload failure and connection-budget correction

The first integrated product passed the fourteen component gates and ordinary
semantic/read/write-fault qualification (binary
`c3cba3dd5fcc149186ff0e900ec89ed9a646091d08486d3157fe155a04dafd9c`). However,
`cpp-writer-intent-calibration-20261008T153818Z` failed response correctness in
its first source lane. POST returned 500 instead of 201 and several GETs failed.
Only 31 responses validated before acquisition stopped; no scored performance
result or Node comparison exists for this generation. Process retirement and
unchanged input receipts were retained.

The same-owner diagnostic `cpp-writer-intent-diagnostic-20261008T153951Z` also
failed, with complete retained ledgers. Three standalone Query jobs returned BUSY
at the admission boundary after 69, 69, and 72 attempts and approximately 100 ms
parked time. The unbound writer intent had entered Ready while old read jobs owned
both physical connections. Ready then parked those old readers, while the writer
could not bind a connection. This is a connection-ownership cycle, not a reason
to extend timeout or shrink the workload.

The revised invariant is conjunctive: an unbound writer requires one actual
healthy available connection and no incompatible native read/cleanup owner
before Ready. With all slots still owned it remains Draining, keeping old leases
runnable so they can return a connection. If no owner can release any usable
connection, the primitive returns Unusable instead of waiting forever. A bound
transaction COMMIT already owns its exact connection and does not need a spare.
A new two-connection regression exercises both old owners continuing while
Draining, one returning its lease, Ready then binding the writer, and the
remaining old reader pausing only after that permission is safe.

The revised component test passes, and read-only C++ review found no remaining
issue in this transition. Fresh full component and product qualification are
running under `cpp-writer-connection-budget-components-20261008T154309Z` and
`cpp-writer-connection-budget-product-20261008T154309Z`. No acceptance or speedup
is established by this correction until the unchanged workload completes.

### Corrected candidate calibration

The revised binary `9f9d47605effea77469f29c3c028b4061d4c99e273fc9938f3f8e5ecf7b8b258`
passed full ordinary product qualification and the exact fourteen selected
component gates. `cpp-writer-connection-budget-calibration-20261008T154506Z`
completed the unchanged four-way workload and independent replay with 56,000
valid responses, 1,600 lifecycles, 9,600 revisions and unchanged inputs.
Source/artifact write p95 values were 69.038917/73.771459 ms, versus
52.784792 ms Node sync and 117.437084 ms Node workers. All applicable single-round
floors passed; Node-sync write ratios were 1.307932/1.397589. No causal improvement
percentage is claimed from separate acquisitions. The ten-round acquisition
`cpp-writer-connection-budget-ten-rounds-20261008T154836Z` is running and is not
yet acceptance evidence.

### Ten-round stage acceptance — 2026-10-09

The corrected product completed ten rounds in
`cpp-writer-connection-budget-ten-rounds-20261008T154836Z`, with 560,000 valid
responses, 16,000 lifecycles, 96,000 revisions and complete independent replay.
Every one of 320 paired per-round floors passed against both Node controls.
Source/artifact write p95 medians were 70.810459/73.188688 ms; maximum paired
ratios against Node sync were 1.522837/1.632725. Startup, aggregate and read
latencies, CPU per valid response, peak RSS and throughput each passed their own
floor in every round. Runtime/build source pins and scored binary identities
were reauthenticated before completion.

This accepts the bounded writer-admission design for the exact fixed C++ mixed
workload generation. The full report is
`docs/completed/vj-cpp-mixed-workload-acceptance-2026-10-09.md`. Overall language,
other workloads, strategy/platform, installation and release lifecycle acceptance
remain separate. The retained failed candidate remains failed evidence.
