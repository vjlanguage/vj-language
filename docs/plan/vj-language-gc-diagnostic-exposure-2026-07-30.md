# VJ GC Diagnostic Exposure

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-023.3`  
**Status:** Stable diagnostic fields exposed via `std.gc` on the VM path.
Structured export is owned by `VJLANG-LT-023.4`
(`docs/plan/vj-language-gc-structured-export-2026-07-30.md`).

## Surface

| Item | Path |
|---|---|
| VJ module | `stdlib/std/gc.vj` |
| Metric IDs / C snapshot | `include/vj/gc_diagnostics.hpp` |
| VM fill + counters | `src/runtime/gc_diagnostics.cpp`, `src/vm/vm_stdlib_gc.cpp` |
| Builtin | `_gc_metric(id: int) -> int` |
| Native symbol | `vj_gc_metric` (zeroed snapshot; native lacks VM object heap) |

## Exposed fields (camelCase)

`heapBytes`, `peakHeapBytes`, `liveObjects`, `totalAllocatedBytes`,
`totalFreedBytes`, `objectsAllocated`, `objectsFreed`, `gcCycles`,
`totalGcTimeUs`, `lastGcTimeUs`, `incrementalSteps`, `incrementalCycles`,
`totalIncrementalTimeUs`, `isCollecting`, `allocationRateBytesPerSec`
(lifetime average), `rootCount`, `rootStackCount`, `rootGlobalCount`,
`rootTempCount`, `rootReturnedCount`, `finalizersInvoked`.

Classification authority: `docs/plan/vj-language-gc-diagnostic-vs-internal-2026-07-30.md`.

## Rules

1. Read-only diagnostics; not a GC control plane (`024`).
2. No hard-real-time pause claims from `*GcTimeUs`.
3. Native path exposes the same API with zeroed heap metrics until it shares
   the VM object-heap counters.
4. Invalid metric IDs return `-1`.

## Verification

`scripts/checks/language/check_vj_gc_diagnostics_vm_native.sh` runs
`tests/misc/testGcDiagnosticsSurface.vj` on VM and native.
