# VJ GC Observability Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-023.1`  
**Status:** Inventory of current heap, allocation, pause, root, and finalizer
data. Stable diagnostic surface remains `VJLANG-LT-023.2`; public exposure
`VJLANG-LT-023.3`.

## Scope

Catalog what GC observability data already exists in the C runtime versus what
is missing for product diagnostics. This task does **not** add `std.gc` or
change collector behavior. Hard-real-time pause bounds remain out of scope
(`FOUNDATION-012` / Stage Three exit goal).

## Active collector path

| Path | Status |
|---|---|
| Mark-sweep `GC` (`include/vj/gc.hpp`, `src/runtime/gc.cpp`) | **Active** — `vj_runtime` creates via `gc_create`; `vj_runtime_get_stats` reads `gc_get_stats` |
| Generational `GenGC` (`include/vj/gen_gc.hpp`) | Present with richer nursery/old/large stats; **not** wired as the runtime default GC |
| Public `stdlib/std/gc.vj` | **Present** (`VJLANG-LT-023.3`) — metric snapshot via `_gc_metric` |

## Heap data

| Datum | Source | Available today | Notes |
|---|---|---|---|
| Current heap bytes | `GCStats.current_heap_size` | Yes (C) | Copied to `VjRuntimeStats.current_memory_usage` |
| Peak heap bytes | `GCStats.peak_heap_size` | Yes (C) | Copied to `VjRuntimeStats.peak_memory_usage` |
| Config max heap | `GCConfig.max_heap_size` | Yes (C config) | `0` = unlimited; not a live metric |
| Nursery / old / large split | `GenGCStats.current_*` | GenGC only | Not on active mark-sweep path |
| Live object count | `GCStats.live_objects` | Yes (C) | Updated during collect |

## Allocation data

| Datum | Source | Available today | Notes |
|---|---|---|---|
| Total bytes allocated | `GCStats.total_allocated` | Yes (C) | Lifetime counter |
| Total bytes freed | `GCStats.total_freed` | Yes (C) | GC frees |
| Objects allocated / freed | `GCStats.objects_*` | Yes (C) | Lifetime counters |
| Allocation rate | derived | **No first-class field** | Needs time window + samples (`VJLANG-LT-023.3`) |
| Allocator/TLAB breakdown | `AllocatorStats` / mem profile | Separate subsystems | Not unified with `GCStats` |

## Pause / timing data

| Datum | Source | Available today | Notes |
|---|---|---|---|
| Total GC time | `GCStats.total_gc_time_us` | Yes (C) | Microseconds |
| Last cycle time | `GCStats.last_gc_time_us` | Yes (C) | Last STW/incremental cycle |
| GC cycle count | `GCStats.gc_count` | Yes (C) | Also `VjRuntimeStats.gc_collections` |
| Incremental steps / cycles | `GCStats.incremental_steps`, `incremental_cycles` | Yes (C) | Active GC supports incremental API |
| Incremental time | `GCStats.total_incremental_time_us` | Yes (C) | |
| Write-barrier hits | `GCStats.write_barrier_hits` | Yes (C) | |
| Current phase | `gc_get_phase` / `GCPhase` | Yes (C) | Idle/mark/sweep/finalize |
| Hard pause bound | — | **Never claimed** | Observability only |
| Per-mutator pause histogram | — | **Missing** | Needed for product reports (`VJLANG-LT-023.4`) |

## Root data

| Datum | Source | Available today | Notes |
|---|---|---|---|
| Root linked list | `GC.roots` / `GCRoot` | Yes (internal) | Types: stack / global / temp |
| Root debug name | `GCRoot.name` | Optional | |
| Root count API | — | **Missing** | No `gc_root_count` |
| Root source breakdown | — | **Missing** | No public tally by `GCRootType` |
| VM returned roots | `VjVM.returned_roots*` | VM-internal | Separate from `GC.roots` |
| Task-local roots | concurrency/task notes | Partial | Not aggregated into `GCStats` |

## Finalizer data

| Datum | Source | Available today | Notes |
|---|---|---|---|
| Per-type finalizer slots | `GC.finalizers[GC_TYPE_COUNT]` | Yes (internal) | `gc_register_finalizer` |
| Object has-finalizer flag | `GC_FLAG_FINALIZER` | Yes | |
| Pending finalizer queue depth | — | **Missing** | Finalize phase exists; no counters |
| Finalizers invoked count | — | **Missing** | Not in `GCStats` |
| Finalizer wall time | — | **Missing** | |

Product rule (existing contracts): finalizers are leak-safety, not the primary
cleanup path (`defer` / explicit close).

## Existing access surfaces

| Surface | What it exposes | Product-facing? |
|---|---|---|
| `gc_get_stats` / `gc_print_stats` | Full `GCStats` dump | C/debug only |
| `gc_reset_stats` | Clears counters | C/debug only |
| `gc_dump_objects` | Object walk | C/debug only |
| `vj_runtime_get_stats` | Subset: collections, current/peak memory | C runtime |
| `GcStatsView` (`gc_view.hpp`) | C++20 view over `GCStats` | Internal C++ |
| VJ source / stdlib | — | **None** |

## Gaps for later owners

1. **`VJLANG-LT-023.2`** — Classify each field as stable diagnostic vs internal.
2. **`VJLANG-LT-023.3`** — Expose heap size, allocation rate, pause time,
   incremental steps, live objects, root sources on a product-safe surface.
3. **`VJLANG-LT-023.4`** — Structured export for benchmarks/bug reports.
4. **`VJLANG-LT-023.5`** — Overhead and failure behavior of the diagnostic path.
5. Do not invent a second stats model for GenGC until it is the active path;
   inventory GenGC fields but keep mark-sweep as the baseline.

## Verification

`scripts/checks/language/check_vj_gc_observability_inventory.py` verifies this inventory names
the active GC path, `GCStats` fields, root/finalizer gaps, and absence of
`std.gc`.
