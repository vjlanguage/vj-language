# C++ Database Statement and Transaction Owner

Status: implemented and qualified for the fixed ordinary-source write workload;
overall language performance acceptance remains open.

## Disposition and evidence

Backend services and automation require durable writes, explicit transactions,
and predictable resource cleanup. These belong to the standard-library host,
not language instructions or benchmark handlers. One host binding table and one
job lifecycle make the implementation and failure behavior easier to inspect.
The additional cost is checked completion metadata and a transaction state per
live transaction. No Rust or Cargo change is authorized.

The crypto-stage ordinary application probes stop at DbExecute. The SQLite worker
already supports Execute, while DatabaseTaskService admits only Open, Query and
Close. This is a missing general host capability, not a measured SQLite performance
bottleneck. A benchmark cannot bypass refresh-token persistence to appear faster.

## Mature mechanisms

[Go database/sql](https://go.dev/src/database/sql/sql.go) provides a transaction
with exclusive connection ownership and terminal completion. VJ adopts the lease
boundary, not Go's entire API. [SQLite transactions](https://www.sqlite.org/lang_transaction.html)
require observing autocommit after failures: some errors abort a transaction while
others leave it active. [SQLite authorization](https://www.sqlite.org/c3ref/set_authorizer.html)
allows transaction-control statements to be rejected during prepare, before effects.

## Boundaries and invariants

Every retained database host has one checked completion descriptor: scalar kind,
canonical checked identity, and any native-record layout. Statement arguments use
one canonical SqlValue codec, including execute-only programs with no row result
layout. All worker arguments are detached; only the execution owner publishes
Tasks, source values or native capabilities. Admission shares a finite job/byte
budget including requests waiting for leases and undrained completions.

A native Transaction capability shares an owner-only state. It borrows its database
owner and exclusively owns one lease while idle; a worker owns that lease during
one operation. Jobs retain the state while accepted work is pending. The service
tracks weak states, so it does not keep an abandoned transaction alive. Final state
release rolls back the lease before it returns to the pool. Source aliases refer
to the same transaction and cannot reuse it after terminal completion. A unique
shared service identity rejects foreign transaction capabilities.

Transactions have Active, Finishing and Done states and at most one worker in
flight. Commit/rollback admission changes Active to Finishing immediately; earlier
accepted statements run first, later statements are rejected. Normal SQL cannot
issue BEGIN, COMMIT, ROLLBACK or SAVEPOINT; trusted connection methods own control.
SQLite implicit rollback changes the transaction to Done and rejects its queued
work. A failed terminal operation also ends the capability and rolls back before
releasing the connection. Retrying a failed commit on the same capability is not
supported by this selected terminal API.

Database close ends pool admission, rejects waiting statements, retires idle
transaction leases, and lets leased worker operations finish before close settles.
Active transaction completions during close cannot restore an idle lease. Service
destruction joins native work, rejects pending Tasks, and retires transaction leases
before scheduler/value destruction. Idle cleanup may call SQLite rollback on the
owner thread; this correctness design does not claim zero blocking cleanup cost.
Native statements are not yet interruptible; live long-running query cancellation
remains an explicit lifecycle limitation, not a proven timeout guarantee.

## Result and error contract

Execute returns direct affected rows, including zero. DDL returns zero; trigger
writes do not inflate the direct count. Query publishes canonical owned rows.
Nullable query/execute map SQLite operation errors to absence; malformed source
handles, checked signatures, capacity exhaustion and publication failures remain
errors. Nullable Int success uses the runtime's boxed scalar representation;
nullable rows success keeps its checked array handle. Strict operations reject
on SQLite failure. Partial publication never masquerades as success.

## Migration and acceptance

Replace the query-only owner and its binding methods rather than adding a parallel
write lane. Preserve the SQLite provider, worker admission primitive, and capability
model only where their ownership contracts fit. Update all callers/tests to the
new binding owner. Enable database Task tests across all five supported solutions.

Validate affected rows, nullable success/error, parameter bytes, read/execute-only
sources, fixed transaction connection ownership, ordering, commit/rollback,
implicit abort, duplicate terminal calls, raw-control rejection, abandonment,
close with idle/active/waiting transaction work, and destructor retirement. Review
C++ ownership and failure paths, run focused and sanitizer gates sequentially, then
qualify normal login and persisted category edits through ordinary vj run. Freeze
fresh products before any equivalent Node performance comparison. Performance is
unknown until that application contract passes.

## Executed acceptance and evidence

Five fresh ReleaseFast product bundles pass 85 ordinary source checks and 55
component executions. Native full CTest passes 42/42; seven native ASan/UBSan
components pass, including SQLite connection, worker queue and Task service.
Checks cover nullable results, execute-only graphs, transaction ordering and
terminal admission, rollback, implicit abort, raw-control rejection, close with
idle/active/waiting work, and abandonment wakeup. Actual collection-driven release
of a source transaction remains a broader gate; the native abandonment test proves
final-state release and dispatch-to-pump wake ordering.

C++ review found and fixed two lifecycle defects: releasing an abandoned idle
transaction must wake lease waiters, and transaction-state inspection in completion
handling must catch exceptions and retire work. Component configuration also
caught a duplicate SQLite worker test registration; the duplicate was removed,
the single timeout retained, and all five products rebuilt. Original diagnostic
records are retained under `pre-cmake-registration-fix`; final scores below use
the corrected freeze. No production C++ change followed that freeze.

The final postcheck verifies 7,328 source inputs, 15 product binaries and 100
standard-library resources. Compared with the crypto freeze, only 13 C++ owners
and two source fixtures changed; no Rust or Cargo input changed. Review, frozen
identities, raw comparisons, test results, reproduction helpers and before/after
owner snapshots are preserved in the [111-file evidence manifest](../plan/evidence/cpp-database-writes-2026-10-02/SHA256SUMS.json) (unavailable).

## Equivalent application measurements

Node 24.14.1 and VJ run on the recorded Apple M4/macOS environment. Five strategies
run ten alternating VJ/Node pairs each, 10,000 requests per process, concurrency 16,
keep-alive, `category-edit` / `authenticated-category-edit-v1`. Each process gets
the same reset isolated database. Normal login and one validated PATCH per client
precede sustained timing; these are included in all-path readiness. Every measured
response has validated status, body and relevant headers. Exact final database
state is independently checked before and after graceful shutdown, plus public
HTTP reads. All 1,000,000 measured responses qualify; no forced shutdown is used.

Readiness is spawn to the first valid /health response. All-path readiness includes
normal authentication and initial writes. Source caches and timing diagnostics are
disabled. This is cold source compilation with normal OS filesystem behavior;
it is not an OS page-cache-cold experiment or a validated warm-artifact run.
Migration/provisioning occurs before the sweep, outside readiness, for both lanes.
End RSS is not peak memory. Every adverse round remains in the evidence.

Ratios are medians of same-round VJ/Node pairs. Intervals are deterministic 95%
percentile bootstrap intervals for those medians, 10,000 samples, seed 20261002.
Absolute medians need not divide to the paired ratio. Thirty median/interval gates
pass: throughput lower bounds exceed 0.5 and all cost upper bounds stay below 2.
This does not claim every individual round meets a threshold. Complete language,
full-application differential parity, sustained load and platform acceptance are
not established. No before/after write speedup is claimed: the previous crypto
product could not execute DbExecute.

### Absolute values and paired uncertainty

| Strategy | Metric | VJ median | Node median | Paired ratio | 95% ratio interval |
| --- | --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | Ready, ms | 57.8506 | 60.3674 | 0.9577 | 0.9024–0.9686 |
| cpp-native-baseline | All paths ready, ms | 111.8959 | 132.4631 | 0.8472 | 0.8031–0.8516 |
| cpp-native-baseline | Valid responses/s | 3700.1158 | 3234.8853 | 1.1380 | 1.1230–1.1599 |
| cpp-native-baseline | p95, ms | 4.9672 | 8.5168 | 0.5844 | 0.5703–0.6006 |
| cpp-native-baseline | CPU ms/response | 0.3520 | 0.2870 | 1.2282 | 1.2115–1.2470 |
| cpp-native-baseline | End RSS, MiB | 83.7734 | 94.9688 | 0.8805 | 0.8778–0.8881 |
| cpp-typed-slot-interpreter | Ready, ms | 51.6886 | 60.5994 | 0.8489 | 0.7759–0.8653 |
| cpp-typed-slot-interpreter | All paths ready, ms | 106.7196 | 133.5310 | 0.7944 | 0.7609–0.8078 |
| cpp-typed-slot-interpreter | Valid responses/s | 3582.7315 | 3260.3823 | 1.0955 | 1.0801–1.1186 |
| cpp-typed-slot-interpreter | p95, ms | 5.1465 | 8.5279 | 0.6033 | 0.5924–0.6106 |
| cpp-typed-slot-interpreter | CPU ms/response | 0.3665 | 0.2850 | 1.2887 | 1.2718–1.2963 |
| cpp-typed-slot-interpreter | End RSS, MiB | 44.8750 | 94.8984 | 0.4718 | 0.4713–0.4738 |
| cpp-tiered-jit | Ready, ms | 57.9017 | 61.4064 | 0.9462 | 0.9012–0.9716 |
| cpp-tiered-jit | All paths ready, ms | 113.3035 | 134.8353 | 0.8415 | 0.8213–0.8499 |
| cpp-tiered-jit | Valid responses/s | 3662.0011 | 3186.5630 | 1.1502 | 1.0085–1.2154 |
| cpp-tiered-jit | p95, ms | 5.0850 | 8.7076 | 0.5892 | 0.5729–0.7383 |
| cpp-tiered-jit | CPU ms/response | 0.3795 | 0.2895 | 1.3109 | 1.2978–1.3288 |
| cpp-tiered-jit | End RSS, MiB | 104.7734 | 94.8438 | 1.1033 | 1.0932–1.1068 |
| cpp-trace-jit | Ready, ms | 58.5443 | 60.3347 | 0.9913 | 0.9467–1.0378 |
| cpp-trace-jit | All paths ready, ms | 113.8238 | 134.9680 | 0.8551 | 0.8340–0.8823 |
| cpp-trace-jit | Valid responses/s | 3529.1483 | 3177.2999 | 1.1090 | 1.0946–1.1269 |
| cpp-trace-jit | p95, ms | 5.1984 | 8.7653 | 0.5955 | 0.5899–0.5989 |
| cpp-trace-jit | CPU ms/response | 0.3745 | 0.2930 | 1.2760 | 1.2678–1.2897 |
| cpp-trace-jit | End RSS, MiB | 60.6484 | 95.0078 | 0.6384 | 0.6376–0.6405 |
| cpp-whole-program-aot | Ready, ms | 58.4153 | 60.9942 | 0.9623 | 0.9399–1.0050 |
| cpp-whole-program-aot | All paths ready, ms | 116.2554 | 135.7598 | 0.8586 | 0.8548–0.8736 |
| cpp-whole-program-aot | Valid responses/s | 3722.8859 | 3177.3899 | 1.1520 | 0.8589–1.1849 |
| cpp-whole-program-aot | p95, ms | 5.0510 | 8.6437 | 0.5817 | 0.5673–1.9321 |
| cpp-whole-program-aot | CPU ms/response | 0.3450 | 0.2885 | 1.2028 | 1.1858–1.2127 |
| cpp-whole-program-aot | End RSS, MiB | 84.2266 | 94.7734 | 0.8888 | 0.8875–0.9027 |

## Remaining root-cause work

The ordinary C++ source owner already returns before historical generic IR
construction; the quoted 75 ms region is absent. These fresh ready ratios are
0.8489–0.9913, not the historical 3.28–3.60. This comparison does not establish
which earlier replacement caused the startup difference. Refresh exclusive CPU
and allocation attribution within full semantic checking and checked CFG handoff,
then replace only costs established by that profile. Required uncalled-body
validation remains before side effects.

Write CPU/response ratios remain 1.2028–1.3109. Faster throughput and latency do
not erase that cost. Attribute request work across checked execution, value/JSON
construction, database detach/publication and scheduling before selecting the
next owner replacement. Add long-duration and lifecycle acceptance, peak memory,
first-response distributions, validated warm artifacts and broader platform/
semantic coverage. Long-running SQLite interruption remains unimplemented.

## Reproduction

The retained products are under
`zig-out/performance/cpp-database-writes-2026-10-02`. Inputs are frozen by
`source-identities.json`, bundles by `builds.json` and resources by
`resource-identities.json`. Reproduction requires that exact source and environment;
a later source change must create a new freeze rather than reuse these scores.
Run each command to completion before the next:

```sh
python3 zig-out/performance/cpp-database-writes-2026-10-02/build_five.py
python3 zig-out/performance/cpp-database-writes-2026-10-02/component_five.py
python3 zig-out/performance/cpp-database-writes-2026-10-02/native_checks.py full
python3 zig-out/performance/cpp-database-writes-2026-10-02/native_checks.py asan
python3 zig-out/performance/cpp-database-writes-2026-10-02/qualify_sources.py
python3 zig-out/performance/cpp-database-writes-2026-10-02/compare_five.py
python3 zig-out/performance/cpp-database-writes-2026-10-02/summarize_five.py
```
