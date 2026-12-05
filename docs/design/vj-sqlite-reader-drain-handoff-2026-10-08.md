# Drain admitted readers at writer handoff

Status: rejected and retired policy; ordinary correctness passed, write latency failed.

## Owning boundary and hypothesis

The exact native failure is a standalone read returning SQLITE_BUSY at sqlite3_step after 114 ms of predominantly waiting, overlapping four successful commits. Writer tickets order only writers. A new writer can currently acquire another connection while an older read remains in native busy waiting. The hypothesis is that a writer handoff must first provide already-admitted read leases a quiescent opportunity to finish. This does not identify an exact lock holder or prove all latency costs explained.

## Policy

At a queued or granted-but-unbound writer reservation, stop admitting new standalone leases. The oldest writer retains its FIFO ticket but cannot bind a connection while any prior lease, rollback or native cleanup is still active. Admission waits on the host owner and occupies no additional connection or worker. Once those owners retire, bind the writer and reopen ordinary read admission on the remaining connections.

A bound transaction writer keeps permitting standalone reads. Consequently, a transaction that pins a connection and awaits a separate read is not blocked for its whole lifetime. At its retirement, an old admitted read completes before the next writer is bound. This is a transition barrier, not a transaction-lifetime exclusive lock. It does not eliminate SQLite cache-spill conflicts within one active transaction or external-process locks. If either still rejects the workload, this candidate is insufficient.

## Invariants and failures

Writer FIFO ordering, writer ticket ownership until retirement acknowledgement, lease generation, cancellation, byte/job budgets and native busy timeout remain unchanged. Reader draining includes native rollback/cleanup, not merely the leased flag. Unusable closed slots do not have to become available for progress. Allocation failure after ticket reservation leaves the reservation cancellable; cancellation/close removes its pending authority. Reopening reader admission occurs only after writer binding. No new SQL, statement replay, timeout increase, WAL/durability change or public API is introduced.

The pool remains local to one database resource. It does not coordinate separate resources opening the same file or external processes. Those cases retain native SQLite timeout/error behavior and require separate correctness coverage.

## Acceptance and rejection

Component tests must demonstrate old-read-before-next-writer ordering, no new reads during draining, cancellation reopening admission, concurrent read through an active transaction writer, retirement/rollback, close and allocation failure. Then rebuild ordinary C++ source/artifact products, pass semantic/read/write-fault checks and run the unchanged four-writer/twelve-reader mixed workload. Evaluate the bounded worker/connection budget as a separate composition only after the handoff policy passes correctness. No concurrent scored benchmarks and compilation.

Every claimed gain requires ten paired rounds and all existing Node floors. If mixed correctness still fails, reject the gate and continue with the reviewed resumable native operation ownership design. If write p95 worsens or another floor fails, investigate admission duration and request continuation costs; do not declare success from eliminated HTTP errors alone.

Backend value is avoiding internal repeated-writer interference with admitted readers. Agent value is a small auditable ownership transition with direct falsification. Placement is the C++ SQLite pool admission owner. Performance benefit remains unknown and Rust remains unchanged.

## Two-worker calibration and next composition

The ordinary two-worker/two-file-slot generation passed semantic, literal-read and write/fault gates and all four mixed acquisition cohorts. [Independent replay](../plan/evidence/cpp-reader-drain-product-20261008T093802Z/mixed/replay.json) (unavailable) passed correctness but failed write-p95 floors: source 126.531541 ms / Node synchronous 54.220542 ms = 2.333645816; artifact 123.270625 ms = 2.273504108. No ten-round score was started for this policy alone. Source throughput was 510.665688 valid responses/s, artifact 532.929368, versus Node synchronous 573.198631 in this single paired acquisition. These are one-round measurements, not stable acceptance or proof of improvement.

The next candidate composes the verified handoff with the previously designed bounded resource policy: workers = clamp(hardware hint or 2, 1, 4), file connections = max(2, workers), private memory connections = 1. Worker and connection counts remain independent immutable construction inputs. This is the same cap previously rejected without handoff, not a sequence of increasing caps. Its numerical benefit remains unknown. The original standalone budget candidate remains rejected.

Permanent slot loss after failed cleanup now produces terminal pool admission instead of temporary BUSY when no lease/cleanup owner can restore capacity. The regression interrupts native rollback through SQLite's public progress callback, waits for the failed slot to retire, verifies terminal writer/reader rejection, then closes the pool and acknowledges cleanup at the closed-owner boundary. Cancelled granted-but-unbound heads are tested both with and without a successor.

## Composition result and owning-cost attribution

[Four-worker composition replay](../plan/evidence/cpp-reader-handoff-budget-product-20261008T094831Z/mixed/replay.json) (unavailable) validated all four cohorts (56,000 responses and 1,600 complete lifecycles) but failed both write-p95 comparisons against Node synchronous: source 164.924333 / 47.877917 ms = 3.444684801; artifact 162.225958 ms = 3.388325311. This is one paired round, not sustained acceptance. No ten-round score was started.

The [complete instrumented composition](../plan/evidence/cpp-reader-handoff-budget-diagnostic-20261008T095459Z/handoff-cost-comparison.json) (unavailable) contains the same 61,208 native jobs, 35,205 standalone read jobs and 5,201 writer owner records as the earlier baseline diagnostic. The native-error ledger contains no rejected worker operations in this sample. However, observed writer reservation-to-binding p95 increased from 0.064 to 14.136 ms, and writer request-to-grant p95 from 1.516 to 21.925 ms. These are independently measured owning-phase distributions; their percentiles cannot be added or equated to an HTTP critical path. The gate waits for all leases, including ordinary computation and owner publication, instead of only conflicting busy readers. Native read wall time also increased while aggregate read CPU changed much less; wall-minus-CPU is not exclusively lock waiting.

The whole-reader-drain gate and its resource-budget composition were removed from current C++ source. Their exact implementations, component tests and product binaries remain archived. The terminal-unusable-slot correction and its interrupted-cleanup regression were retained independently. The next design must release native workers during actual eligible BUSY and coordinate only that conflict, rather than serializing every admitted read at writer boundaries.
