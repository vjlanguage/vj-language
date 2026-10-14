# VJ Runtime Observability

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Product-facing reference for measuring VJ runtime and GC behavior without
claiming hard-real-time or portable performance guarantees.

**Owner task:** `VJLANG-LT-027.2`  
**Related:** Stage Three (`VJLANG-LT-022` … `027`), claim wall `026.5`,
GC-default boundary `027.3` / `FOUNDATION-012`.

## What this covers

| Surface | Purpose |
|---|---|
| `std.gc` diagnostics | Host-local heap / pause / root / finalizer snapshots |
| `std.gc.exportReport()` | Single-line JSON for benches and bug reports |
| Product-lane perf gates | Warm wall-time regression checks (`026`) |
| GC control boundaries | What product shapes may configure (`024`) — not via `std.gc` today |

## Import

```vj
import gc from "std.gc"
```

## `std.gc` — diagnostic API (read-only)

`std.gc` is a **diagnostic** module. It does not collect, set heap limits, or
start background GC. Control knobs live in the C `gc.h` / runtime config path
and are product-profiled under `024`; public VJ control APIs are not implied
by this reference.

### Snapshot helpers

| Function | Meaning |
|---|---|
| `heapBytes()` | Current heap bytes |
| `peakHeapBytes()` | Peak heap bytes |
| `liveObjects()` | Live object count |
| `totalAllocatedBytes()` / `totalFreedBytes()` | Lifetime byte counters |
| `objectsAllocated()` / `objectsFreed()` | Lifetime object counters |
| `gcCycles()` | Collection cycle count |
| `totalGcTimeUs()` / `lastGcTimeUs()` | Observed GC time (µs), not an SLA |
| `incrementalSteps()` / `incrementalCycles()` | Incremental progress counters |
| `totalIncrementalTimeUs()` | Cumulative incremental time (µs) |
| `isCollecting()` | Whether a collection is in progress |
| `allocationRateBytesPerSec()` | Lifetime average allocation rate |
| `rootCount()` and `root*Count()` | Root census by source |
| `finalizersInvoked()` | Finalizer invocation count |
| `metric(id)` | Raw metric by numeric ID (`gc_diagnostics.h`) |
| `exportReport()` | JSON object, schema `vj.gc.diagnostic.v1` |

Invalid metric IDs return `-1`.

### Example

```vj
import gc from "std.gc"

func reportHeap() {
    println("heapBytes=" + gc.heapBytes())
    println("lastGcTimeUs=" + gc.lastGcTimeUs())
    println(gc.exportReport())
}
```

### VM vs native

| Path | Behavior |
|---|---|
| VM | Metrics filled from the active mark-sweep object heap |
| Native | Same API; object-heap fields may be zero until native shares VM counters |

## Product performance observations

Three product benches under `benchmarks/product/` support host-local warm
wall-time gates:

- Metrics / commands: `docs/plan/vj-language-perf-regression-metrics-2026-07-30.md`
- Baseline: `benchmarks/product/perf_baseline_v1.json`
- Local/CI: `make check-vj-product-perf-gate`

A green gate is an **observation** on a recorded environment. It is not a
portability, QPS/FPS, hard-real-time, or release claim. See
`docs/plan/vj-language-perf-claim-wall-2026-07-30.md`.

Required reporting shape:

```text
Observation: product-lane warm wall-time gate (026.4) passed on
  hostOs=<…> hostArch=<…> buildMode=<…>
Non-claim: not a portability, hard-real-time, QPS/FPS, or release guarantee.
```

## GC control (not `std.gc`)

| Topic | Contract |
|---|---|
| Incremental budgets / manual collect | `024.1` |
| Heap limits / alloc failure | `024.2` |
| No background GC thread on active path | `024.3` |
| Server / game / tool profiles | `024.4` |
| Regression map | `024.5` / `zig build test-gc` |

Active runtime GC is mark-sweep (`gc.h`). Generational `GenGC` is not the
default product collector.

## Non-claims (always)

1. No hard-real-time pause or frame bound from `*GcTimeUs` or product benches.
2. No cross-host portability from a green perf gate.
3. No QPS/FPS marketing numbers from Stage Three gates.
4. Finalizers are leak-safety hooks, not a substitute for explicit `close`.
5. `exportReport()` is for diagnosis, not an SLA certificate.

## Evidence commands

```text
python3 scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py
make check-vj-product-perf-gate
./scripts/checks/language/check_vj_gc_diagnostics_vm_native.sh
./scripts/checks/language/check_vj_gc_export_report_vm_native.sh
zig build test-gc
```

## Plan-document index

| Topic | Document |
|---|---|
| Observability inventory | `docs/plan/vj-language-gc-observability-inventory-2026-07-30.md` |
| Diagnostic vs internal | `docs/plan/vj-language-gc-diagnostic-vs-internal-2026-07-30.md` |
| Exposure | `docs/plan/vj-language-gc-diagnostic-exposure-2026-07-30.md` |
| Structured export | `docs/plan/vj-language-gc-structured-export-2026-07-30.md` |
| Control profiles | `docs/plan/vj-language-gc-control-product-profiles-2026-07-30.md` |
| Perf claim wall | `docs/plan/vj-language-perf-claim-wall-2026-07-30.md` |
| Stage Three evidence | `docs/plan/vj-language-stage-three-perf-gc-evidence-2026-07-30.md` |
