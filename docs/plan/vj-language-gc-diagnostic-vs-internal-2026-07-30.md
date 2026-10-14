# VJ GC Diagnostic versus Internal Interfaces

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-023.2`  
**Status:** Classification contract for inventory from `VJLANG-LT-023.1`.
Public exposure remains `VJLANG-LT-023.3`; structured export `023.4`.

## Scope

Split current GC observability into **stable diagnostic** (safe to expose to
product tooling and future `std`/`C` diagnostic APIs) versus **internal
runtime** (collector/VM implementation detail). This task does not ship a
public VJ API and does not claim hard-real-time pause bounds.

Baseline inventory: `docs/plan/vj-language-gc-observability-inventory-2026-07-30.md`.

## Classification rules

1. **Stable diagnostic** fields are scalar snapshots that survive collector
   algorithm changes as long as the active runtime GC path remains mark-sweep
   (or a documented successor with the same product meanings).
2. **Internal runtime** fields may be renamed, removed, or algorithm-specific
   (gray stacks, phase machines, GenGC-only splits, pointer lists).
3. Derived rates (allocation rate, pause histograms) are diagnostic **concepts**
   but are not yet first-class fields; they stay deferred until `023.3`/`023.4`.
4. Debug printers (`gc_print_stats`, `gc_dump_objects`) are internal tooling,
   not stable ABI.
5. Finalizer registration tables and root linked lists are internal; product
   cleanup remains `defer` / explicit close.

## Stable diagnostic surface (product-bound)

These may be exposed by `023.3` as read-only snapshots (names may camelCase at
the VJ boundary later):

| Field / concept | C source today | Meaning |
|---|---|---|
| `heapBytes` | `GCStats.current_heap_size` / `VjRuntimeStats.current_memory_usage` | Live heap bytes |
| `peakHeapBytes` | `GCStats.peak_heap_size` / `VjRuntimeStats.peak_memory_usage` | Peak heap bytes |
| `liveObjects` | `GCStats.live_objects` | Currently live GC objects |
| `totalAllocatedBytes` | `GCStats.total_allocated` | Lifetime allocated bytes |
| `totalFreedBytes` | `GCStats.total_freed` | Lifetime GC-freed bytes |
| `objectsAllocated` | `GCStats.objects_allocated` | Lifetime object alloc count |
| `objectsFreed` | `GCStats.objects_freed` | Lifetime object free count |
| `gcCycles` | `GCStats.gc_count` / `VjRuntimeStats.gc_collections` | Completed GC cycles |
| `totalGcTimeUs` | `GCStats.total_gc_time_us` | Cumulative GC time (µs) |
| `lastGcTimeUs` | `GCStats.last_gc_time_us` | Last cycle duration (µs) |
| `incrementalSteps` | `GCStats.incremental_steps` | Incremental steps taken |
| `incrementalCycles` | `GCStats.incremental_cycles` | Completed incremental cycles |
| `totalIncrementalTimeUs` | `GCStats.total_incremental_time_us` | Cumulative incremental time |
| `isCollecting` | `gc_is_collecting` | Whether a cycle is in progress |

Deferred but classified **diagnostic** (must be added before product exposure
claims completeness for `023.3`):

| Concept | Status |
|---|---|
| `allocationRateBytesPerSec` | Derived; not a stored field yet |
| `rootCount` / `rootSources` | Missing tally API |
| `finalizersInvoked` / pending depth | Missing counters |

## Internal runtime surface (not product ABI)

| Item | Why internal |
|---|---|
| `GC` / `GCObject` / `GCRoot` pointer structures | Ownership and layout are collector-private |
| `GC.roots` linked list walk | Not a stable enumeration ABI |
| `GC.finalizers[]` type table | Registration is runtime-internal |
| `GCPhase` / gray stack / sweep cursor | Algorithm state machine |
| `write_barrier_hits` | Tuning/debug counter; may vanish under other collectors |
| `GCConfig` knobs (stress, log, growth) | Control plane owned by `024`, not observability ABI |
| `gc_dump_objects` / `gc_print_stats` / `gc_reset_stats` | Debug helpers |
| `GcStatsView` / C++ wrappers | Implementation convenience |
| `GenGCStats` nursery/old/large/card/remembered-set fields | Not on active default path; promote only when GenGC is default |
| `VjVM.returned_roots*` | VM host-call ownership detail |
| Allocator/TLAB/`mem_profile` breakdowns | Parallel memory subsystems; unify later under an owner task |

## Boundary to adjacent owners

| Owner | Responsibility |
|---|---|
| `VJLANG-LT-023.3` | Expose stable diagnostic fields only |
| `VJLANG-LT-023.4` | Structured export of diagnostic snapshots |
| `VJLANG-LT-023.5` | Overhead/failure of diagnostic reads |
| `VJLANG-LT-024` | Control knobs (budgets, limits, background) — not mixed into diagnostic ABI |
| `FOUNDATION-012` | Forbids hard-real-time pause guarantees |

## Forbidden claims

1. Treating `gc_print_stats` stdout as a stable product interface.
2. Exposing GenGC-only fields as if they were active runtime diagnostics.
3. Promising hard pause bounds from `lastGcTimeUs` / `totalGcTimeUs`.
4. Using finalizer table introspection as a product cleanup API.

## Verification

`scripts/checks/language/check_vj_gc_diagnostic_vs_internal_contract.py` verifies the
classification tables, deferred diagnostic concepts, and forbidden claims.
