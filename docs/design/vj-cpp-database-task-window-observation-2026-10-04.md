# Bounded C++ database task observation

## Status and purpose

Implemented and component-verified on macOS ARM64 on 2026-10-04. This is a diagnostic capability, not an execution optimization or a performance result. Fresh full-product builds, ordinary application qualification, and sustained equivalent VJ/Node acquisition remain pending. Rust code is unchanged by this work.

The full schema-1 ledger retains at most 262,144 jobs by default. At four database jobs per request this is insufficient for longer captures. Repeating short captures has not reproduced the four retained scored p95 failures. The new collector removes the job-count storage limit for bounded-duration observation and exposes temporal phase costs.

## Design and mature implementation comparison

Go's [FlightRecorder source](https://go.dev/src/runtime/trace/flightrecorder.go) retains recent generations using a moving ring; its [configuration](https://pkg.go.dev/runtime/trace#FlightRecorderConfig) describes retention age and a size hint. [JFR Recording](https://docs.oracle.com/en/java/javase/24/docs/api/jdk.jfr/jdk/jfr/Recording.html) supports age/size retention for disk recordings. These mechanisms establish explicit retention boundaries. VJ's current experiment needs all windows within a declared horizon and avoids periodic diagnostic file writes during measured execution. It therefore uses a fixed array, not ring eviction. Unlimited duration, bounded memory, all temporal windows, and shutdown-only output cannot all be guaranteed together.

Set `VJ_CPP_DATABASE_TASK_TIMELINE_FILE` and explicitly select `VJ_CPP_DATABASE_TASK_TIMELINE_MODE=windows`. An absent or `full` mode retains schema 1. Unknown nonempty modes fail when observation is enabled. Without the file variable, observation returns before reading clocks or allocating storage.

The collector owns 4,096 one-second windows, starting at the service's monotonic opening time. Storage is fixed at `4096 * sizeof(Window)` plus fixed owner metadata. Rows contain detached numeric data; workers continue to send timestamps through the existing authoritative completion queue. No task, value, lease, worker, or runtime reference is retained by the collector. The owning service remains responsible for unique IDs and exactly-once retirement.

Each row belongs to its settlement-end window. Its entire lifetime and phase intervals are charged to that window; these are not exclusive wall-time costs incurred inside the window. Accepted worker rows contribute seven statistics: total job lifetime, service lease, queue admission wait, worker wall, owner handoff, settlement, and worker CPU. Rows without worker execution contribute only total lifetime. Zero CPU samples remain valid samples.

Every statistic preserves sample count, checked sum, minimum, maximum, count at or above 20 ms, and the complete row producing its maximum. Equal maxima choose the smaller job ID. Different phases preserve independent exemplars. These statistics cannot reconstruct a percentile or correlate every request with every database job.

## Evidence completeness and failures

Schema 2 opening records declare the horizon, width, payload bytes, slow threshold, retirement bucket semantics, and `fullJobLedger: false`. Nonempty window records include all counts, ten outcome counts, and seven statistics; absent windows are empty within the declared horizon. Closing records separately disclose `allJobsCounted`, `allWindowsRetained`, overflow-job count, and settlement failures.

Jobs beyond the horizon continue contributing to global lifecycle and outcome counts. They do not silently replace earlier windows. Horizon exhaustion is sticky and makes `allWindowsRetained` and `complete` false. `complete` means a complete bounded summary with successful settlements, never a complete individual ledger. Unretired jobs also make completeness false. Malformed rows, arithmetic overflow, unavailable output, invalid mode, and write/close failure invalidate observation. All arithmetic checks precede summary mutation. Copying and moving the collector are disabled to preserve storage ownership invariants.

## Product placement and complexity

This mechanism belongs to internal runtime diagnostics. It supports investigation of backend task latency without expanding VJ syntax or public language APIs. Explicit schema and failure states make captures independently inspectable by agents. The cost is one internal collector, bounded enabled-observation memory and per-retirement numeric accounting. Disabled observation does not allocate the window array. Enabled overhead has not yet been quantified against ordinary execution.

## Verification

The final source-bound receipt and snapshots are retained in [final verification](../plan/evidence/cpp-database-task-window-integration-final-2026-10-04/verification.json) (unavailable). Compilation and original integration logs are retained in [build verification](../plan/evidence/cpp-database-task-window-integration-2026-10-04/verification.json) (unavailable). Binaries remain under `zig-out/performance/cpp-database-task-window-integration-2026-10-04/bin/` with recorded hashes.

Two C++20 standalone test executables compiled with `-O2 -Wall -Wextra -Wpedantic -UNDEBUG`; both compilation commands and final test commands exited zero. The pure collector checks 300,000 rows, exact counters and sums, fixed payload, retirement boundaries, out-of-order rows, independent phase maxima, equal-max ties, zero CPU, missing worker phases, ten outcomes, malformed intervals, invalid configurations, horizon exhaustion, and checked-sum overflow without partial mutation.

The independent Python verifier checks ten existing full/disabled/failure cases and eight window-mode cases, including 300,000 serialized observations, horizon overflow, invalid mode and disabled mode. It verifies exact outcome distributions, lifecycle counters, conservation, all exemplar fields, reconstructed phase durations, empty statistics, schema identities and bounded output. Generic, C++ and Python source reviews approved the final changes. These tests do not qualify an ordinary full application or establish benchmark improvement.

## Next acceptance

1. Build a fresh selected C++ product and record its binary, build flags and all relevant inputs.
2. Qualify ordinary source execution, complete semantic checking, durable writes, shutdown, and schema-2 reconciliation on real application tasks.
3. Use a declared duration below the retention horizon, fixed equivalent workloads, alternating VJ/Node order and separately reported ordinary/observed captures. Bound request-span storage as well as task summaries.
4. Report per-window valid responses and latency alongside phase statistics. Preserve failures, logs, final database state and exact product identities.
5. Select the next execution or storage change only from reproduced current costs. The existing four scored p95 failures and production cutover gates remain open.


## Subsequent ordinary-product admission

The [fresh trace-JIT product capture](vj-cpp-window-observation-product-results-2026-10-04.md)
subsequently passes ordinary-source application qualification: 400,000 validated
VJ/Node writes, 800,146 reconciled C++ jobs, complete bounded summaries and raw
final-cohort database archival. This advances the full-product diagnostic gate,
not performance acceptance or arbitrary-duration soak coverage. Its retained
67.711 ms worker exemplar requires current-product VFS attribution next.
