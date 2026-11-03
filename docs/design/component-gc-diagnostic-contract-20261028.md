# Component GC diagnostic repair contract

Status: implementation pending; fixed-zero allocation defect reproduced.

The public diagnostic functions must observe the unified component owners.
They must not read the legacy VM or treat tracing-disabled counters as zero.
Backend leak investigations and agent diagnosis require actual observations.
This belongs in the runtime host binding and owner statistics, with no new
execution selector or collector.

Reference: Go's [runtime metric definitions](https://go.dev/src/runtime/metrics/description.go)
distinguish cumulative allocations/frees, current objects, and last-GC live
memory. Adopt that separation, rather than treating every field as one heap
size. This reference is design input, not verified VJ implementation evidence.

## Invariants and boundaries

- Heap entries, task entries, shared environment cells, and closure records
  must have explicit metric domains; exclude code caches and native external
  memory unless independently measured. Do not silently label one domain as
  whole-runtime memory.
- Increment allocation counters only after successful publication. Increment
  freed counters only at committed retirement. Slot reuse counts as a new
  allocation. Failed allocation/publication must not change committed totals.
- Read statistics only on their execution owner thread outside collector
  mutation. The snapshot owns values, never pointers or references into slots.
- Counters are per runtime generation, independent of diagnostic trace enablement.
  Retained frames continue observing their own generation during replacement.
- Collection counts and durations describe completed joint collections; rejected
  root graphs and failed pre-sweep allocation do not claim a completed cycle.
- No additional GC roots, host effects, cancellation changes, or fallback paths
  are introduced. Snapshot allocation failure follows the existing host error
  boundary. Integer overflow must be explicit, never wrap to false small values.
- Shared storage makes byte totals non-additive. Define unique-storage accounting
  before exposing byte totals; unsupported measurements must remain unavailable.

## Required acceptance

Verify live and cumulative counts before allocation, after allocation, with
rooted survivors, after unrooted collection, and after slot reuse. Include task
and environment domains, invalid roots, failed allocation, and tracing disabled.
Test source/program/AOT API results and serialized report consistency. Compare
ordinary workload overhead before accepting always-on accounting.

Reproducer: `docs/plan/evidence/aarch64-macos-gc-fixed-zero-20261028T2` retains a
Bytes value across `gc.objectsAllocated()` and consumes it afterwards; the
current producer exits 1 with `GC_ALLOCATION_COUNTER_ZERO`. This source-only
diagnostic uses the uninstalled repaired `std.gc`, not release acceptance.

Task-close alias behavior is a separate pending architecture decision. It must
not be guessed while implementing GC statistics.
