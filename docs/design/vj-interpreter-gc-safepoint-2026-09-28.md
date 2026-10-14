# Interpreter Collection Safepoint Placement

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Finding

The release interpreter checked the managed-heap threshold after every CFG
instruction. The heap's only production allocation sites are shared capture
cells and closure objects created by `MakeClosure`. Most interpreted
instructions therefore paid for a heap live-count read and a threshold branch
without being able to change heap size. The public-route profile separately
shows that CFG interpretation is on the CPU path; it does not measure the
exclusive cost of this check.

A 250,000-request ordinary source-lane replay exposed a second allocation
domain that this policy ignored. The VJ process ended at 1,608,925,184 bytes
RSS while the equivalent Node process ended at 129,875,968 bytes. This was one
diagnostic pair, below the scorecard's ten-pair gate, so it is not a qualified
memory score. During the VJ run RSS rose from 818 MiB at 14 seconds to 1,571
MiB at 33 seconds. Every response passed the existing status, body, and header
oracle. The interpreter retains terminal tasks in `TaskArena` after the HTTP
callback owner releases its external root. The collector can reclaim those
tasks, but its normal trigger only observes managed closure/cell allocations.
This request path creates terminal tasks without reliably creating a new
closure, so task reclamation can be postponed indefinitely.

## Decision

Use one allocation-pressure policy for managed heap objects and task records.
The compiler-provided capture list lets the interpreter count only shared
captures that do not already refer to a cell, plus the closure object itself.
The task arena separately counts task allocations since the last collection.
At a `MakeClosure` safepoint, collect if either domain reaches its threshold;
the current frame and task graph are valid roots at that point. At the HTTP
callback completion boundary, collect when the task-allocation budget is
exhausted. This boundary runs after the callback result has been converted to
an owned HTTP response DTO and delivered to the waiting connection, so the
temporary VJ task result is no longer needed by the host. In-flight callback
tasks remain roots until their own responses complete. Recompute heap pressure
after collection and clear task allocation debt only after a successful
collection.

Task allocations form a separate accounting domain because most VJ values are
Rust-owned and do not consume `ManagedHeap` slots. Trigger collection every
1024 task allocations as an initial bounded-work interval: for the observed
route mix this bounds uncollected terminal-task volume to a small fraction of
the measured multi-gigabyte growth. The threshold is an implementation policy,
not a user-visible guarantee; post-fix long-run RSS and CPU must validate or
replace it.

This follows the mature-runtime principle that collection work is coupled to
allocation pressure and explicit safe points, rather than polled on every
unrelated operation. Go's runtime tests a heap trigger against allocation
pressure, while V8 tracks allocation limits and has young-generation
collection. VJ adapts only the trigger discipline: one synchronous owner runs
its existing precise mark/sweep collector at a frame safepoint or a completed
host-callback boundary. This evidence does not select a generational or
concurrent collector.

## Invariants

1. Every VJ-managed heap allocation is accounted for by the `MakeClosure`
   safepoint: one closure object and zero or more newly created shared cells.
2. Every task-arena insertion increases task allocation debt. A successful
   runtime collection resets that debt; failed collection preserves it.
3. Before collection, the current activation, parked synchronous callers,
   globals, reachable tasks, and externally retained closures remain roots.
4. Callback completion collection runs only after host response conversion;
   active callbacks and their results remain rooted until transfer completes.
5. Capture cells installed while constructing the closure remain reachable
   through the frame before the closure object is published.
6. Collection frequency is governed by allocation pressure; moving
   the check earlier can collect before an allocation rather than immediately
   after it, but cannot expose a not-yet-published value to collection.
7. Adding a new managed-heap or task allocation site requires accounting for
   it in this shared policy.

## Validation

Correctness requires the full engine suite, existing precise-root tests, and a
regression that verifies task-allocation pressure causes unreachable terminal
tasks to be reclaimed while externally rooted and nested reachable tasks
survive. Performance uses the same ordinary VJBlog public-route workload. A
post-fix long-run run must validate every response and report memory, CPU,
throughput, p95, and startup; a single diagnostic replay does not qualify the
scoreboard.

Sources: [Go runtime heap-trigger implementation](https://go.dev/src/runtime/mgc.go),
[Go allocation path](https://go.dev/src/runtime/malloc.go),
[V8 heap implementation](https://github.com/v8/v8/blob/main/src/heap/heap.cc),
[V8 garbage collection design](https://github.com/v8/v8/blob/main/docs/heap/garbage-collection.md).
