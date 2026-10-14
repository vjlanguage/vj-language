# Current C++ write task timeline results

Status: complete diagnostic acquisition, independent timeline replay and final
cohort database archival. Scope: the fixed application on ARM64/macOS with the
retained PERSIST-generation products. This is not a new performance score or a
production cutover acceptance result.

## Evidence

Evidence directory:
`docs/plan/evidence/cpp-current-wal-task-timeline-2026-10-04/`.

Three cohorts each contain ten alternating C++/Node process pairs, 10,000
authenticated category edits per process at concurrency 16. All 60 processes
retired normally. Independent replay reconstructed 600,000 client request spans
and validated 30 completed C++ database services with 1,202,190 task records.
No timeline or client diagnostic records were dropped. The original synchronous
Node v24.21.0 SQLite comparator and ordinary C++ source command were used.

The acquisition, replay and archive commands returned zero, with source identity
and process-group retirement confirmed in their receipts. Replay summary SHA-256:
`7fc02fb483f56f1fc422f0c7c3571a31eb7c84ebd10fd54176d40764ac8fb8cf`.
Final database archive manifest SHA-256:
`6c2f5f39faed1ffedd0825e7728c358dd38cc7415ef7ff1c8c0e55c5ea177247`.
Three final cohort states and existing sidecars were preserved byte-for-byte;
separate verification copies passed integrity and exact committed-state checks.
These are not archives of all 60 individual process database states.

## Observed intervals

The table shows the maximum observed duration in each disjoint task phase,
excluding database-open jobs, across the ten C++ processes in that cohort.
Different columns can refer to different jobs and rounds. Units are milliseconds.
These maxima must not be added to construct request latency.

| C++ policy / storage | Service lease | Worker queue admission | Worker execution | Result handoff | Settlement |
|---|---:|---:|---:|---:|---:|
| Trace JIT / WAL FULL | 16.026 | 7.008 | 2.122 | 6.268 | 0.157 |
| Native baseline / WAL FULL | 16.287 | 8.426 | 1.866 | 8.622 | 0.078 |
| Whole-program AOT / DELETE FULL | 51.586 | 10.917 | 15.969 | 12.208 | 0.025 |

No non-open task phase reached 20 ms in either WAL cohort. In the AOT/DELETE
cohort, 37 service-lease intervals reached 20 ms; none of its other non-open
phases did. The longest AOT service-lease interval occurred in round 9 on a
`DbExecuteOrNull` job. That job's worker CPU time was 0.561792 ms. This local
observation identifies where that task waited; it does not establish why the
connection was unavailable or explain an earlier request p95 failure.

The client-observed p95 ranges were 2.506–3.405 ms for trace JIT/WAL,
2.388–3.201 ms for native/WAL, and 4.640–5.802 ms for AOT/DELETE. No previously
scored p95 failure recurred in these instrumented processes. Client event-loop
delay maxima reached 8.733, 10.428 and 14.500 ms respectively; these clocks are
not mapped to server task clocks and cannot attribute particular requests.

## Conclusions and next experiment

The capture does not identify the cause of the sealed comparison's three trace
JIT/WAL failures or its AOT/DELETE failure. Nonrecurrence cannot establish a fix.
The previous failures, including the 5.459611 paired p95 ratio, remain unresolved.
Neither a tracing-policy defect nor a SQLite defect follows from this capture.

The next experiment must first distinguish observation effects from intermittent
environment or execution effects. Use the same retained trace-JIT product and
WAL/FULL/NORMAL contract, alternate ordinary uninstrumented and timeline-enabled
acquisitions, and retain both results. Do not compare a new binary or storage
profile against the old scores. If enabling the diagnostic changes the tail
distribution, reduce or separate the observation mechanism before relying on
further instrumented captures for attribution. No instrumented observation may
replace the ordinary product's performance acceptance.

If tails recur with complete timelines, inspect the affected process's service
lease, worker execution and result handoff phases. Escalate to the already
qualified syscall observer only after current-product admission and when the
worker interval warrants it. Preserve request mapping and clock limitations;
job-count totals or CPU/wall subtraction cannot establish exclusive HTTP costs.

The production default, installed CLI, packaged release, other public execution
surfaces and valid-artifact startup still require their own qualification.
Rust/Cargo inputs remained unchanged. The overall goal remains active.
