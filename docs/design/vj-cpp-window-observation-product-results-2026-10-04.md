# C++ window observation: fresh product results

## Status and scope

A fresh guarded ReleaseFast build selected `cpp-trace-jit` through the actual
`-Dcpp-solution=cpp-trace-jit` flag. Ordinary `vj run` source execution completed
real application writes with schema-2 window observation. Acquisition,
independent replay and database archival all returned zero with confirmed
process-group retirement. Rust/Cargo inputs remain unchanged.

This qualifies the observation mechanism on this product and workload. It is
not a five-policy performance update, a long-duration soak, a repair of earlier
p95 failures, or full production cutover. Each process's sustained load lasted
about 15 seconds; this is ten times the previous 10,000-request capture size.

## Evidence and equivalence

The [sealed evidence directory](../plan/evidence/cpp-window-product-admission-2026-10-04/README.md) (unavailable)
contains 55 authenticated files totaling 27,899,820 bytes. The fresh product's
187 files are pinned separately and retained in `zig-out/performance/`.
A manifest pins 72,898 source/build inputs, and selected changed sources are
copied into evidence. It is not a standalone archive of every build input.
All 3,399 Rust/Cargo input hashes match the earlier five-policy baseline.

Two pairs use opposite runtime orders: VJ/Node, then Node/VJ. All four application
processes finish 100,000 authenticated category edits at concurrency 16, totaling
400,000 validated responses. Both use the declared WAL/FULL/NORMAL storage
contract. Ordinary source startup, disabled source cache, synchronous Node
SQLite, exact body/header validation, committed-state checks, independent reopen,
and graceful shutdown remain enforced by the pinned producer. Client diagnostics
are enabled, request spans are disabled, and performance scoring is disabled.

Independent replay authenticates the outer command-manifest receipt, all
comparator/workload identities, product inventory, report and ledger hashes.
It reconciles global and window lifecycle/outcome counts, reconstructs each
phase maximum from its complete exemplar, and verifies client window counts and
absence of dropped diagnostics. It does not reconstruct client percentiles,
align client/server clocks, or map HTTP requests to database tasks.

One final cohort database/sidecar set is preserved byte-for-byte. A separate
immutable verification copy passes integrity and exact committed-item checks.
This is the last cohort state, not all four intermediate process states.

## Bounded task summaries

| C++ process | Retired jobs | Nonempty one-second windows | Overflow jobs | Summary complete |
|---|---:|---:|---:|---|
| PID 48498 | 400,073 | 16 | 0 | Yes |
| PID 49084 | 400,073 | 16 | 0 | Yes |

Both exceed the earlier default full-ledger capacity of 262,144 jobs without
increasing collector storage. The declared horizon remains 4,096 seconds. This
supports more tasks within a bounded duration; it does not guarantee arbitrary
duration or retain every individual job.

Phase maxima below are milliseconds. Each column can refer to a different job;
these maxima must not be added to construct a request latency. Whole job
intervals belong to the retirement window, not exclusive time spent inside it.

| Process | Total job | Service lease | Queue admission | Worker wall | Owner handoff | Settlement | Worker CPU |
|---|---:|---:|---:|---:|---:|---:|---:|
| 48498 | 17.169 | 17.028 | 12.774 | 9.846 | 4.505 | 0.036 | 0.840500 |
| 49084 | 70.463 | 70.445 | 9.411 | 67.711 | 6.886 | 0.028 | 0.418250 |

PID 48498 has no phase sample at or above 20 ms. PID 49084 has 16 total-job,
15 service-lease, and one worker-wall sample at or above 20 ms; its other phase
counts are zero at that threshold.

The maximum worker is PID 49084, job 26957, operation 49 (`DbExecuteOrNull`),
retirement window 1. Its wall interval is 67.711 ms and its own worker CPU is
0.030750 ms. Queue admission for that same job is 0.001 ms, service lease
0.342 ms, handoff 0.018 ms and settlement 0.001 ms. Publication and settlement
succeed without a worker error. The [complete exemplar](../plan/evidence/cpp-window-product-admission-2026-10-04/largest-worker-exemplar.json) (unavailable)
is retained against the authenticated ledger hash.

This localizes one current long elapsed interval inside database worker
execution. It does not distinguish SQLite work, filesystem calls, blocking,
or descheduling. Low CPU alone does not prove disk service time. The separate
70.445 ms lease maximum is not assigned to the same job, and the summaries
cannot prove that all 15 long leases were caused by this worker.

## Client observations and limits

The pinned producer reports the following diagnostic client values:

| Runtime / round | Load duration, ms | Client p95, ms |
|---|---:|---:|
| C++ / 1 | 15,111.567416 | 2.621958 |
| Node / 1 | 14,677.072250 | 4.180875 |
| Node / 2 | 14,673.131208 | 4.198625 |
| C++ / 2 | 15,315.017958 | 2.692791 |

These percentiles are producer-reported observations; individual request spans
were not retained for independent percentile reconstruction. They do not
replace uninstrumented scored results. The four previously failed individual
p95 gates remain unresolved. A single long worker among hundreds of thousands
of jobs is insufficient to explain those pooled-p95 failures.

## Next owning investigation

The task-count limitation is resolved for bounded captures and fresh product
admission passes. The next diagnostic work should qualify the existing VFS and
syscall observer against this exact new product, then partition current long
worker invocations without double counting nested calls. Preserve FULL sync,
NORMAL locking, ordinary source startup and matched workload semantics.

Longer temporal captures also need an explicit client retention bound: the
existing client diagnostic defaults retain 2,000 windows at 100 ms. Captures
beyond roughly 200 seconds must adjust the observation design before running;
nonzero dropped diagnostics must fail admission. This limit must not be hidden
by pooled percentiles or discarded records.

Production default selection, installed/release execution identity, remaining
public legacy owners, valid-artifact startup and broader language/workload/target
acceptance remain incomplete. No Rust fallback is justified by these results.
