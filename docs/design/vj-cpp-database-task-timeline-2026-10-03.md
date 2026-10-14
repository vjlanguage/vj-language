# Database Task Timeline: Attribution Contract

Status: the C++ diagnostic component is implemented. Ten standalone observer
scenarios and three focused Debug targets pass, including real worker/service
integration. Five ReleaseFast ordinary products also pass 155 source contract
gates; enabled-observer application acquisition remains pending. No equivalent workload has been measured with this observer. This does not change database behavior or select a runtime
optimization. Rust and Cargo remain outside the work scope.

## Evidence and question

The verified constant-address five-policy acquisition retains three category-edit
p95 failures: tiered JIT rounds two/eight and AOT round three. All responses and
persisted state validate. No runtime timeline was enabled in those scored rounds,
so their causes remain unassigned. The subsequent client-diagnostic raw reports
were lost with generated storage before archival; terminal observations are not
accepted as reproducible diagnostic evidence.

Current source uses DatabaseTaskService for admission, pool leases, task settlement
and result publication; SqliteWorkerQueue moves detached requests/results through
NativeWorkerQueue. Worker completion explicitly wakes HostLoop. There is no fixed
polling interval in this owner. Existing SqliteCostProfile aggregates thread CPU
inside a connection but does not separate lease waiting, queue waiting, SQLite wall
time or owner-thread completion delay. That gap prevents attribution of a tail to
CPU work versus waiting.

The first question is which disjoint database-task interval expands during a slow
operation. A database job is not a complete HTTP request, and settling its external
task is not executing the awaiting VJ continuation. Neither distinction may be
hidden in labels or conclusions.

## Mature mechanism and fit

[Go execution tracing](https://pkg.go.dev/runtime/trace) separates runtime events
and uses logical tasks to connect work across goroutines, while regions describe
same-goroutine intervals. Adopt that ownership principle using VJ's existing job
identity, without copying Go's scheduler or introducing a second request system.
[Node performance hooks](https://nodejs.org/docs/latest-v24.x/api/perf_hooks.html)
provide client event-loop observations; event-loop utilization is not CPU usage.
These are mechanisms for attribution, not evidence that VJ's scheduler is faulty.

## Boundaries and conserved intervals

One service epoch plus its monotonic job ID identifies an accepted database task.
Carry only numeric observation state with the existing detached request/result;
never copy SQL, parameters, credentials or rows into diagnostic records.

| Timestamp | Owner | Meaning |
|---|---|---|
| admitted | DatabaseTaskService | External task and retained work successfully admitted |
| submitAttempt | DatabaseTaskService | Lease acquired, immediately before attempting worker queue admission; acceptance recorded separately |
| workerStart | SQLite worker | Request dequeued, immediately before domain execution |
| workerEnd | Same SQLite worker | Domain operation and its error mapping complete |
| resultTaken | DatabaseTaskService | Authoritative completion removed from queue |
| settled | DatabaseTaskService | Typed result published or rejection settled |

For a completed worker job, timestamps are ordered and adjacent differences sum
to admitted-to-settled wall time. submitAttempt-minus-admitted includes service/lease
admission waiting; workerStart-minus-submitAttempt includes queue admission/mutex work and queue waiting; workerEnd-minus-
workerStart includes SQLite execution and its internal waits; resultTaken-minus-
workerEnd includes result handoff and owner scheduling; settled-minus-resultTaken
includes result conversion and external-task settlement. A separate worker thread
CPU delta, with its clock reads nested inside the worker wall interval, measures CPU work inside workerStart/End. Do not add overlapping parent
intervals or subtract aggregate process CPU from these durations.

Closure, transaction retirement, admission rejection and shutdown paths have
explicit outcome records and present-phase masks. Missing worker timestamps must
not be synthesized or interpreted as zero execution time. Transaction operations
retain the same lease and job lifecycle as production. Observation records do not
own values, leases or tasks and cannot extend their lifetime.

## Concurrency, storage and failure

Read diagnostic configuration once at service creation. With observation disabled,
create no observer storage/file and read no clocks; preserve queue, lease and task
semantics. Enabled storage is bounded and preallocated. Owner-thread service state
and worker-produced numeric fields communicate through the existing queue mutex
and detached move boundary. No shared unsynchronized counter or extra worker wake
is introduced. Stop/join workers before consuming final records or destroying the
observer. Write records after drain; perform no per-job file I/O during load.

Use one qualified process monotonic clock across worker and owner timestamps, and
thread CPU clocks only within one worker operation. Clock errors, ordering errors,
output failure, dropped records, incomplete accepted jobs and capacity truncation
invalidate attribution. A record timestamp from the VJ process must not be aligned
with Node client timestamps without an explicit clock/anchor contract.

The initial ledger does not cover HTTP arrival, all Runtime/GC activity, or the
scheduler's settled-to-resumed interval. If database intervals cannot account for
the observed delay, extend the owning scheduler/request timeline rather than
assigning unexplained time to SQLite. Temporal correlation selects investigation;
it alone is not a causal performance conclusion.

## Implementation and acceptance order

1. Implement one C++ observer and detached observation state in the database
   service/worker owners. No generic queue behavior, Rust code, language semantics,
   benchmark shortcut or alternative execution path changes.
2. Independently check successful queries/writes, errors, transactions, lease
   waiting, queue rejection, shutdown, terminal records, clock failures and bounded
   storage. Check phase conservation and worker/owner lifetime, with reviewed code.
3. Qualify the changed C++ product through ordinary source contracts before
   acquiring the fixed persisted-write workload. Store raw reports, logs, manifests
   and numeric records directly under retained evidence storage, independently of
   generated product directories. Authenticate source/products before and after.
4. Treat every enabled-observer acquisition as instrumented and unscored. Preserve
   all original scored failures. Determine whether the disjoint database intervals
   explain new tail episodes; explicitly retain any unassigned cost.
5. Only then select an owning runtime/persistence redesign and verify correctness
   plus uninstrumented equivalent performance. No gain is predicted from tracing
   itself and no full-goal claim follows from a diagnostic cohort.

## Standalone qualification

The observer compiles with C++20 and `-Wall -Wextra -Wpedantic -Werror`. An
independent Python JSON reader verifies ten scenarios: disabled observation, a
complete worker interval, shutdown without dispatch, rejected queue admission,
bounded record truncation, failed task settlement, reversed timestamps, missing
worker timestamps, a directory output target and an unavailable output directory.
The completed worker fixture conserves five disjoint intervals of 10, 10, 30, 30
and 30 ns; these are synthetic correctness checks, not performance measurements.
Settlement failure and truncation invalidate the completion record.

The first attempt exposed a test-fixture error: the queue-rejection fixture
admitted the same row twice. The corrected second attempt passes all ten cases.
Both command/result records and source/binary hashes are retained under
`docs/plan/evidence/cpp-database-timeline-qualification-2026-10-03/`. These checks
do not qualify database execution, the five product policies, or benchmark gains.

### Worker and service integration

The typed-slot C++ Debug build passes `cpp-database-task-timeline`,
`cpp-sqlite-worker-queue` and `cpp-database-task-service`. Real queue tests check
enabled timestamps around submission/completion, disabled zero fields and a
shutdown-drained result. Enabled timing checks are POSIX-only; Windows retains
the existing queue behavior checks without calling the unqualified clock API.
No Windows execution is claimed.

A separate enabled service run produces ten opening records, fifty job records
and ten completion records. The retained independent verifier checks phase masks,
ordered timestamps, interval conservation, unique job identities and terminal
counts. Existing service fixtures deliberately pre-settle a task and cancel a
scheduler; their two publication failures correctly produce `settlementOk=false`
and invalidate their service completion records. They are expected negative
correctness cases, not valid performance samples. The initial integration verifier
incorrectly required every negative case to settle successfully; its failed output
is retained alongside the corrected verifier and final run.

Clock-read failure and disk write/flush failure injection remain unqualified.
The observer still needs ordinary source-product gates and an instrumented
equivalent application acquisition before it can explain any scored tail failure.
This work establishes a tested measurement boundary, not a performance gain.

### Five-policy ordinary-source gates

Each policy builds through the ordinary product command with its C++ build flag.
All 31 source contracts pass for every policy (155 total), including rejected
uncalled-body errors before user effects, canonical import/re-export behavior,
checked conversions, continuations, aggregate/JSON/crypto ingress, route identity
and database writes. Retained evidence is under
`docs/plan/evidence/cpp-database-timeline-five-policy-2026-10-03/`. This qualifies
the changed ordinary source boundary for those contracts; it is not complete
language/application parity or enabled-observer performance evidence.
