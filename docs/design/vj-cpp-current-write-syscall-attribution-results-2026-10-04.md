# Current C++ persisted-write syscall attribution

Status: complete instrumented acquisition and three independent replays on ARM64/macOS. This is diagnostic evidence, not a performance comparison or a runtime fix.

## Scope and acceptance

Three cohorts retain ten alternating VJ/Node pairs: trace JIT with rollback FULL, native baseline with rollback FULL, and trace JIT with local WAL FULL. Each application completes 10,000 authenticated category edits at concurrency 16. The 60 application processes validate 600,000 responses. The 30 VJ database services record 1,202,190 jobs. The syscall replay validates 11,421,620 measured application calls; three migration helpers are retained separately.

Ordinary source execution, complete static checking, the original synchronous Node database implementation, response contracts, populated fixtures, FULL durability, graceful shutdown and exact persisted state remain required. All three final source databases and immediate backups pass independent reopen, integrity and committed-state checks. Product and source identities come from the authenticated retained literal-owner generation; Rust and Cargo inputs remain unchanged.

The external observer forwards fsync, pwrite, close, ftruncate and unlink with their original arguments, return values and errno. Its 216-event, five-thread fixture qualification passes. Client spans, database jobs, syscall lifetimes, input guards and source-bound terminal receipts independently replay. Instrumentation changes timing and memory use; none of these measurements can score performance.

## Observed worker intervals

Times below are milliseconds. Call wall is elapsed time inside the intercepted call, not exclusive storage service time. Bounded observer time is measured instrumentation time and may include scheduling. Residual includes unobserved file locking, full-sync operations, SQLite work, scheduling and instrumentation outside the bounded interval.

| Policy / profile | PID / round / job | Worker wall | Worker CPU | Observed call wall | Bounded observer | Residual | Dominant observation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| native / rollback FULL | 84323 / 9 / 9155 | 12.369 | 0.380916 | 12.205 | 0.039 | 0.125 | unlink: 11.985 |
| native / rollback FULL | 84323 / 9 / 9148 | 9.500 | 0.362875 | 9.361 | 0.053 | 0.086 | pwrite: 9.188 |
| native / rollback FULL | 84323 / 9 / 29902 | 9.476 | 0.457958 | 9.259 | 0.052 | 0.165 | fsync: 9.097 |
| trace / rollback FULL | 66522 / 2 / 37060 | 14.064 | 0.597250 | 0.279 | 0.099 | 13.686 | uncovered worker wait |
| trace / local WAL FULL | 89751 / 7 / 841 | 3.182 | 0.096750 | 3.171 | 0.005 | 0.006 | fsync: 3.147 |

No worker interval reaches 20 ms in this new capture. That does not resolve the earlier 74.422 ms diagnostic job or the earlier scored trace-JIT p95 failure; these are different processes. The current capture cannot retrospectively identify either cause.

Directory sync and close are included in the operation totals; their nested subtotals must not be added again. The native rollback examples have at most 0.002 ms of observed parent-directory calls, so those particular waits are not explained by parent-directory synchronization. This does not establish that directory synchronization is irrelevant in every process.

Across ten application processes per lane, observed rollback fsync totals are 8,157.067 ms for trace VJ versus 8,403.686 ms for its Node comparator, and 8,292.152 ms for native VJ versus 8,455.986 ms for its Node comparator. These pooled syscall totals do not measure exclusive HTTP cost or establish a VJ performance gain. The shared durability path imposes substantial work on both languages.

## Decision and next boundary

A connection-owner handoff rewrite is not yet justified as the cause of long worker waits. Previously captured low-CPU worker intervals and the new uncovered 13.686 ms interval occur inside worker execution; shortening owner completion alone cannot eliminate that time.

The next diagnostic must cover the missing fcntl locking/full-sync boundary and worker scheduling with bounded, independently qualified observation. It must preserve exact function forwarding, errno, lifecycle, ordinary execution, FULL durability and source identities, and retain probe overhead separately. Correlate same-process worker intervals before selecting a runtime change. HTTP request/job mapping remains absent and must be established before claiming exclusive request latency attribution.

SQLite's [atomic commit design](https://www.sqlite.org/atomiccommit.html) explains journal creation, synchronization, database writes and journal deletion. Its [WAL design](https://www.sqlite.org/wal.html) is already a supported, separately disclosed profile in this experiment. Neither mechanism permits skipping durability work or silently comparing different journal profiles. No default-profile change, transaction batching, reduced work or runtime rewrite is selected by this capture.

## Product placement and remaining goal

The fixture owner now creates runtime/data before invoking its migrator. This fixes a setup failure before main without changing the measured product timer, SQL, workload or runtime. Backend benefit is reproducible persisted-write investigation; agent verification gains complete retained state and source-bound replay. Placement is benchmark tooling. Complexity is unconditional directory initialization and external diagnostic evidence; no language feature is added.

The historical 44 ms checking / 75 ms general-IR observation is not the current compiler path. The general-IR owner has been replaced, with checked source lowering and direct first-tier code ownership documented by the [direct code-owner result record; acquisition unavailable](vj-cpp-direct-code-owner-five-policy-results-2026-10-04.md). The [current literal-owner comparison](vj-cpp-literal-owner-five-policy-results-2026-10-04.md) retains the five-policy startup/read/write scores and the unresolved individual p95 gate failure. This diagnostic does not replace those scores.

Default CLI selection, valid-artifact warm startup, broader applications and platform qualification remain open. The overall goal is active.

## Reproduction and provenance

Evidence: `docs/plan/evidence/cpp-current-write-syscall-fixture-owner-2026-10-04/`. The reviewed drivers record exact command/environment identities, qualified probe inputs, retained product authority and fresh fixture roots. Run acquisition only in a new evidence generation; never overwrite this capture. Replays are sequential: client, server, then syscall/worker containment.

The preceding failed syscall stage remains sealed at `../plan/evidence/cpp-current-write-syscall-attribution-2026-10-04/`. Its migration helper failed before measured application startup because the probe constructor could not canonicalize an absent runtime directory. The fixture-owner correction is independently reviewed; the new acquisition passes.

Syscall replay SHA-256: `8638ff4af75e5eb0c84be597a9725a464f6ab3edd67b8a09d1acf2d0cb7be3af`.
