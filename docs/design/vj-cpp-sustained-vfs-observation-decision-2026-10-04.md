# Sustained C++ VFS observation: storage-owner decision

Status: selected design; not implemented or qualified. This document does not
change execution strategy, storage durability, or benchmark acceptance.

## Current evidence and owning limitation

The fresh trace-JIT product admits bounded task summaries across 800,146 jobs.
A DbExecuteOrNull worker takes 67.711 ms wall with 0.030750 ms CPU. Its responsible
syscall is unknown. A future process cannot retrospectively attribute that job.

The separately qualified schema-6 external VFS observer stores every call in a
fixed 524,288-row array and writes it at shutdown. It aborts at capacity. This
bounds total acquisition length rather than only concurrent buffering. Its
qualified hooks do not qualify a replacement storage/publication owner.

## Mechanism comparison

[Go FlightRecorder](https://pkg.go.dev/runtime/trace#FlightRecorderConfig) retains
a moving trace window; its size setting is a hint and takes precedence over age.
[JFR Recording](https://docs.oracle.com/en/java/javase/24/docs/api/jdk.jfr/jdk/jfr/Recording.html)
supports disk recording with size/age retention. These are explicit retention
policies, not guarantees that all historical events remain available.

| Candidate | Evidence retained | Cost or limitation | Disposition |
|---|---|---|---|
| Enlarge the shutdown-only array | Every event below a larger total cap | Memory still grows with acquisition length | Reject as the sustained design |
| Moving ring / triggered snapshot | Detailed recent events | Eviction prevents whole-capture conservation | Useful for a separately declared partial investigation |
| Window aggregates and exact extrema | All aggregate contributions and selected events | Selected worker's dominant call can be omitted | Supplement only |
| Bounded asynchronous chunk streaming | Every event in a successful acquisition | Writer I/O, buffering, publication and failure ownership | Select |

The selected mechanism replaces the external observer's retention owner. It
preserves hooking, callback forwarding, errno, classification and VFS restoration
contracts. It requires a new schema and fresh qualification; it is not a hidden
extension of schema-6 acceptance or a benchmark-only execution path.

## Ownership, identity and publication

A fixed slot pool bounds in-memory buffering. Each admitted call owns one slot
and a globally unique sequence. Parent sequences refer to call identity, never
to reusable slot indices. A completed payload becomes writer-visible only after
all fields and timestamps are initialized. Slot ownership transfers from callback
to writer, then returns to the free pool after successful persistence.

The writer drains independently completed slots in bounded batches. File order
may differ from sequence order. Ordered draining is forbidden: a long xOpen
parent can hold an early sequence while its nested children complete. Waiting
for that parent before freeing later slots could exhaust the pool or deadlock.
Replay reconstructs identities and ancestry before validating containment.

Callbacks must not perform output I/O or hold the pool lock while invoking the
original operation. The writer uses an output path excluded from target
classification and preserves its own errno separately. No worker, lease, task,
value, scheduler or product execution adapter is retained by the observer.

Timestamp names must describe the measured boundary precisely. The final
producer timestamp precedes queue visibility; it cannot bound callback return
or later descheduling. Queue handoff and writer costs must be disclosed rather
than subtracted as if they were exact exclusive observer overhead.

## Lifecycle and failure semantics

Startup records declare schema, acquisition identity, pool capacity, batch size,
sequence convention, hook metadata and operation coverage. Pool exhaustion,
writer failure, unsupported calls, unknown classification or partial lifecycle
invalidates the acquisition visibly. No missing event can be hidden by a
successful completion marker. A missing marker remains incomplete evidence.

Shutdown closes callback admission, requires zero active callbacks, drains and
joins the writer, restores hooks, and closes output successfully. A completed
ledger requires admitted, published and persisted call counts to agree, zero
unknown/dropped calls, and exact sequence conservation. Record pool high-water
mark and any exhaustion state. No observer cleanup can mask an application
lifecycle failure.

The pool size bounds transient buffering, not arbitrary disk usage or guaranteed
writer throughput. Acquisition owners must declare duration/output budgets and
retain failed attempts. Instrumented timings cannot replace ordinary product
scores; streaming I/O effects require a separate observation-control experiment.

## Attribution and supplemental statistics

Root and nested calls remain distinct. Parent xOpen already contains its nested
calls; summing both would double count. For a uniquely matched worker, reconstruct
the union of root observation intervals and partition invocation, measured
observation and residual worker intervals. Residual time may contain unobserved
execution and scheduling, not proven disk or SQLite service time.

Current worker timing lacks thread identity. Timestamp containment alone may
match multiple active worker threads. Accept a unique containment match or mark
attribution ambiguous. Adding a thread identity solely to the existing optional
numeric diagnostic path is a separate design change with its own disabled-path
and schema tests; do not infer thread identity from job order.

Window statistics may supplement the complete ledger, with root/nested counts,
errors, bytes, wall/CPU sums and independent complete extrema by operation/tag.
They cannot substitute for full selected-worker accounting.

## Implementation and acceptance order

1. Implement a pure bounded slot/sequence ownership component, independently
   checking nested reservations, out-of-order completion, reuse, exhaustion and
   accounting. Keep clocks and I/O outside that component.
2. Integrate an external batch writer and new schema. Verify partial writes,
   EINTR, writer errors, publication ordering, shutdown and restoration.
3. Requalify the exact observer source, binary and optimized assembly against
   existing errno/output/concurrency/VFS fixtures and new streaming failures.
4. Admit the exact current C++ product and fixed Node comparator again. Exercise
   ordinary-source durable storage with strict independent ledger reconstruction.
5. Acquire equivalent real application workloads within explicit client and disk
   bounds. Preserve all responses, task summaries, full streamed calls, products,
   process receipts and database state. Retain failures before changing design.
6. Diagnose current long workers from complete evidence, then select a runtime or
   storage change. Validate correctness and repeat uninstrumented comparison.

Backend value is accurate durable-write latency attribution. Agent value is
reconstructible ownership and explicit incomplete evidence. Placement remains
external diagnostics; no public VJ feature is added. The complexity cost is a
pool, asynchronous writer, new replay schema and concurrency/failure qualification.
No expected runtime speedup is assigned to this diagnostic work.

The four earlier p95 failures, default/installed/release cutover, valid-artifact
startup and wider workload/target acceptance remain open. Rust is not selected.
