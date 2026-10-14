# C++ Database Dispatch: Root-Cause Study

Status: investigation and design comparison, not a selected replacement or a
performance gain. All five instrumented cohorts are validated. Per-service backlog analysis has
completed after acquisition stopped. C++ product sources remain frozen. Rust and
Cargo are outside the modification scope.

## Accepted observation

The native-baseline cohort validates 200,000 response bodies and headers, persisted
state and twenty normal process exits across ten alternating VJ/Node pairs. Its
ten VJ service ledgers contain 400,730 jobs, with no dropped or incomplete service
records. Data is instrumented and must not replace uninstrumented performance
scores. Jobs include readiness and qualification work.

| Operation | Jobs | Mean admission-to-settlement | Mean service/lease interval | Mean worker wall |
|---|---:|---:|---:|---:|
| Query | 100,220 | 1,096.986 us | 1,080.250 us | 5.672 us |
| Nullable query | 200,320 | 1,021.167 us | 1,004.644 us | 5.025 us |
| Nullable execute | 100,160 | 1,168.336 us | 938.565 us | 221.550 us |

These are pooled arithmetic means of disjoint intervals, not request latency,
CPU fractions or removable costs. They show where jobs spend wall time. A single
serialized connection at concurrency sixteen naturally creates waiting; moving
that waiting into another queue would not itself improve performance. Maxima of
different phases can belong to different jobs and must not be added together.

Evidence: `docs/plan/evidence/cpp-database-timeline-five-policy-2026-10-03/` contains
the native-baseline raw report, ledger, independently validated summary and command
journal. Other policy results remain attached to their own raw cohorts and are not
inferred from this native-baseline table.

## Source ownership and candidate mechanisms

`DatabaseTaskService::submit` opens one SQLite connection. Each ordinary query
acquires a heap-owned exclusive lease on the owner thread before queue submission.
The completion retains that lease until result conversion and task settlement;
only then does the service return it and dispatch another waiting job. Waiting
jobs are scanned by the owner; unavailable connections produce a busy error and a
pool-status inspection. These are verified source mechanisms, not measured CPU
costs. Their contribution to the total gap remains unquantified.

The category-edit source performs authorization, existence and duplicate checks,
then the update. The observed query/execute counts are consistent with four jobs
per timed edit, plus untimed work; a request-level identity is absent, so the ledger
does not independently prove this mapping for each response. Removing these checks
or weakening persistence would violate the equivalent workload.

The candidate architectural cost is a worker that cannot advance pending ordinary
SQL until the owner takes the preceding result and releases its lease. A slow
owner can therefore propagate delay to all pending jobs. SQL execution, OS scheduling,
owner execution and client interference remain possible causes of the observed
extreme intervals. None is selected as the scored tail root cause yet.

## Mature mechanisms and tradeoffs

[SQLx SQLite worker source](https://raw.githubusercontent.com/launchbadge/sqlx/main/sqlx-sqlite/src/connection/worker.rs)
keeps a dedicated connection worker and uses bounded commands. Its transaction
commands acknowledge execution and handle cancellation after BEGIN or COMMIT;
shutdown drops connection ownership before acknowledgement. Borrow the separation
of connection execution from future completion and the explicit cancellation
contract. Do not assume that a dedicated thread is cheaper, or copy Rust code into
VJ. A thread per connection also has resource costs.

[Go database/sql source](https://go.dev/src/database/sql/sql.go) maintains connection
requests and wait statistics. Borrow explicit waiter ownership and handoff rather
than repeated readiness polling. Its pool model does not eliminate serialization
of a single SQLite writer or change VJ's transaction contract.

Compare three general mechanisms after all cohorts are preserved:

| Candidate | Intended change | Evidence needed before selection |
|---|---|---|
| Explicit lease waiter handoff | Replace repeated map-wide acquisition attempts with owned pending requests | Exclusive CPU attribution of scans, locks and error construction; unchanged close/transaction semantics |
| Connection-owned command executor | Allow pending ordinary SQL to advance without owner-side lease recycling | Backlogged worker-idle gaps and their owner/queue split; complete transaction, failure and cancellation design |
| Existing dispatch with a different pool size | Increase eligible independent work where semantics permit | Locking/isolation and memory-database contracts, workload equivalence and actual benefit; no automatic selection |

Changing pool size or journal/synchronous settings is not an accepted shortcut.
No duplicate permanent database implementation or benchmark-only selector is
proposed. If replacement is selected, it must become the authoritative owner and
retire the old production path after correctness and equivalent benchmark gates.

## Next attribution

Wait until all five acquisitions stop before running heavyweight ledger analysis.
Analyze each service instance separately. For adjacent worker jobs, identify only
cases where the next job was admitted before the preceding worker completed.
Separate the preceding-worker-end to next-submit-attempt gap from next-submit to
next-worker-start. This can reveal idle time while work is already pending. Keep
unclassified gaps, and do not label every gap removable: thread scheduling and
owner wakeups are part of that interval. The ledger has no direct lease-release or
HTTP request/resumption event.

Preserve per-process variation, original slow jobs and absolute timestamps. Correlate
only events using the same process clock; client windows have no shared clock
anchor. A temporal association is a lead, not causal proof. Select a redesign only
after the measured cost can explain a material share of the real application gap;
then define ownership, transaction isolation, cancellation, shutdown and acceptance
before modifying production code.

## Three-policy observation update

Native baseline, typed-slot interpreter and tiered JIT each validate 200,000
responses and 400,730 database jobs. Across these three instrumented cohorts, mean
service/lease waiting for ordinary queries is 1,069.403–1,080.250 us and worker
wall time is 5.583–5.672 us. Nullable-query waiting is 998.724–1,024.661 us and
worker wall time is 4.977–5.025 us. These similar wall-time distributions support
investigating shared connection/dispatch ownership before blaming one execution
backend. They do not prove a redesign's benefit or assign the original scored
p95 failures to this boundary. The subsequent trace-JIT and AOT cohorts also validate 200,000 responses and
400,730 database jobs each. In total, 1,000,000 responses and 2,003,650 jobs validate
across fifty alternating pairs and one hundred normal process exits. No formal
performance score or causal improvement follows from this instrumented data.

## Five-policy backlog result

All fifty VJ service instances pass worker-span conservation: measured worker
wall intervals plus adjacent gaps equal the first-start to last-end span. Each
service contains one open operation and no overlapping worker intervals. The next
job was already admitted for approximately 399,974–399,978 adjacent gaps per policy.

| Policy | Worker wall / span | Backlogged owner admission / span | Backlogged queue scheduling / span | Mean owner admission gap | Largest backlog gap | Owner portion of that largest gap |
|---|---:|---:|---:|---:|---:|---:|
| `cpp-native-baseline` | 82.56% | 11.25% | 3.67% | 8.098 us | 15.545 ms | 14.538 ms |
| `cpp-typed-slot-interpreter` | 81.16% | 13.03% | 3.33% | 9.520 us | 13.438 ms | 8.747 ms |
| `cpp-tiered-jit` | 82.87% | 11.09% | 3.42% | 7.942 us | 14.903 ms | 0.069 ms |
| `cpp-trace-jit` | 80.71% | 13.39% | 3.37% | 9.941 us | 11.524 ms | 0.104 ms |
| `cpp-whole-program-aot` | 80.32% | 13.55% | 3.38% | 9.326 us | 14.304 ms | 14.181 ms |

Worker wall time includes SQLite waits and is not worker CPU. Most of the worker
span is domain execution. Backlogged owner admission contributes 11.09–13.55%
of that span, establishing a measurable shared handoff boundary. It does not
explain all tail events: the largest tiered-JIT and trace-JIT gaps lie mainly
after submission, whereas the largest AOT gap lies mainly before submission.
An ownership redesign cannot be assigned every observed delay or the earlier
scored p95 failures from this data alone.

The next design comparison should remove redundant ownership-driven dispatch
round trips while preserving one connection's serialization, transaction pinning
and normal failure/shutdown semantics. First localize the extreme owner and
post-submission gaps to wakeup/dispatch/OS scheduling, then define and implement
the authoritative connection-command owner. No speedup estimate is accepted from
these percentages; the source path needs an uninstrumented equivalent retest.
