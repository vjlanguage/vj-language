# C++ Task Registry Lifetime Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Decision

The C++ scheduler treats a `Task` handle as a scheduler-owned generational
reference. Active tasks remain scheduler roots until they settle. A terminal
task and its result remain alive only while its handle is reachable from the
root task, a live execution frame, program globals, a live closure, a managed
aggregate, or an explicitly published host root. Unreachable terminal tasks
are reclaimed during the coordinated collection that discovers them, and
their registry slots may be reused only after the slot generation advances.

The scheduler must not retain every completed result as a permanent GC root.
This removes retention from the shared task runtime instead of adding
HTTP-specific cleanup or limiting the benchmark request count.

## Evidence and problem

The ReleaseFast C++ request-path sample found `collect_scheduler_values` and
`ValueStore::trace_reachable` dominating the scheduler callback stack. After
changing the fixed 256-allocation trigger to a live-set-based budget, a
one-round 30,000-request C16 diagnostic reached 488 MiB RSS. That sample is
not a qualified benchmark, but it exposed a retention defect in the current
root policy:

1. `CppTaskScheduler::tasks` appends one `ScheduledTask` for every spawned or
   external task and never reuses a slot.
2. `collect_scheduler_roots` treats every fulfilled task result as live, even
   when no task handle remains reachable.
3. The result can keep managed strings and aggregates live, causing the
   adaptive live-set budget itself to grow with historical requests.

The runtime's `ValueStore::trace_reachable` already preserves non-heap values
encountered in live aggregates. This includes scheduler-local Task handles and
provides the traversal needed to discover handles stored in records, arrays,
and objects.

## Required invariants

- Task handles identify `(scheduler arena, slot, generation)`; stale or foreign
  handles never resolve after slot reuse.
- The root task stays addressable until its result is returned to the product
  caller or the scheduler is destroyed.
- Runnable, running, waiting, and externally pending tasks remain scheduler
  roots regardless of whether source code still holds their handle. Spawned
  work is currently eager and must run to settlement.
- A terminal task remains addressable, and its result remains traced, while
  any live Task handle reaches that slot. This preserves repeat awaits and
  sharing one Task among multiple waiters.
- Task results may themselves contain a managed handle, callable, or Task
  handle. Reachability therefore follows Task results to a fixed point along
  with aggregate and closure references.
- Host-held Task handles are roots only when the host publishes them through
  the scheduler root API. HTTP dispatch already publishes its pending handles.
- Reclamation occurs only after successful tracing and before slot reuse.
  Failure while preparing or sweeping collection leaves task registry state
  unchanged.
- On reclamation, advance the slot generation before reuse. A generation that
  would wrap is retired permanently rather than reused.
- A terminal task with no reachable handle can be discarded; no observable
  awaiter or host owner remains. Failed-task error state follows the same
  lifetime rule as successful result state.

## Collection algorithm

1. Seed value roots from host-published roots, program globals, active frame
   root maps, and the root task result when settled.
2. Trace closure captures and managed aggregates. Collect Task handles found in
   these roots and in the transitive managed-value trace.
3. Validate each discovered handle against scheduler arena, slot bounds, slot
   occupancy, and generation. Add each reached terminal task's result to the
   value roots. Keep active tasks independently rooted.
4. Repeat tracing until discovering task handles, task results, and callable
   captures adds no new reachable task or managed object.
5. Prepare all free lists and collector storage before mutation. Sweep managed
   values and closures, then reclaim unreachable terminal tasks and advance
   their generations. Update the next collection budget from the post-sweep
   live heap and actual root set.

The first implementation remains a single-owner, stop-the-world collector.
Concurrent marking, write barriers, task cancellation, and external I/O
cancellation are separate design decisions and are not implied here.

## Migration and acceptance

Implement this contract in the shared C++ scheduler used by strategies A-E.
Update task-handle encoding and validation, slot allocation/reuse, collector
reachability, and terminal-task result reporting as one change. Keep all Rust
sources and build paths untouched.

Correctness coverage must include repeated awaits, multiple waiters, task
handles in live and dead aggregates, closure captures, nested Task results,
root-task results, pending external tasks across collection, stale handles
after reuse, failed tasks, and allocation-failure atomicity.

Performance validation must compare ordinary cold-source VJ and Node under
the same three-route and full application contracts at the existing 10-pair
gate, and include a sustained workload long enough to expose retained task
state. Report RSS and valid responses independently. The 30,000-request
diagnostic is retained only as the defect-discovery observation, not as a
baseline or a performance claim.

## Mature-runtime principle

The design applies tracing-collector reachability: roots determine liveness,
and an unreachable terminal result is not retained merely because its slot
exists. It complements the live-heap growth pacing principle in the official
[Go GC guide](https://go.dev/doc/gc-guide). The generational slot registry is a
VJ representation choice required to reject stale scheduler handles safely;
it does not copy another runtime's public Task or Future semantics.
