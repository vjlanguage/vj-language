# VJ GC Diagnostic Overhead and Failure Behavior

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-023.5`  
**Status:** Contract and VM/native evidence for diagnostic-path overhead and
failure behavior.

## Scope

Bound how `std.gc` metric reads and `exportReport()` may fail, and what cost
they are allowed to impose. This is not a GC control plane (`024`) and does not
claim hard-real-time pause bounds (`FOUNDATION-012`).

## Failure contract

| Condition | Behavior |
|---|---|
| Unknown / out-of-range metric id | Return `-1`; never throw |
| Non-int metric argument (native binding) | Return `-1`; never throw |
| `exportReport` temporary buffer allocation failure | Return `"{}"`; never throw |
| Null / absent VM snapshot source | Zeroed stable fields; still emit schema `vj.gc.diagnostic.v1` when formatting |
| Native object-heap counters unavailable | Same API; heap/live fields may be zero |

Rules:

1. Diagnostic APIs are fail-soft: they return sentinel values, never abort the
   process or raise a language exception for observability reads.
2. Invalid metric ids stay `-1` on both VM and native.
3. Empty-object export (`{}`) is reserved for allocation failure of the export
   buffer; a successful export always includes `"schema":"vj.gc.diagnostic.v1"`.

## Overhead contract

1. Metric reads and export are **read-only snapshots**. They must not start a
   GC cycle and must leave `isCollecting()` false when called outside an
   in-progress collection.
2. Root tallies may walk stack/global/returned-root slots once per snapshot;
   that cost is intentional and bounded by current root sources, not by heap
   object graph walk for marking.
3. `exportReport()` may allocate one temporary C buffer (stack-preferred) and
   one VJ string for the JSON payload. Metric getters must not allocate VJ
   heap objects beyond the return integer.
4. Repeated diagnostic calls are permitted for tooling; they must remain
   fail-soft under load in the focused fixture (no throw, schema preserved).
5. Timings exposed by diagnostics (`*GcTimeUs`) are observational only — not
   latency SLOs and not hard-real-time evidence.

## Surface under test

| Item | Path |
|---|---|
| Contract | this document |
| Fixture | `tests/misc/testGcDiagnosticOverheadFailure.vj` |
| Gate | `scripts/checks/language/check_vj_gc_overhead_failure_vm_native.sh` |
| APIs | `std.gc.metric`, `std.gc.exportReport`, related getters |

## Verification

`scripts/checks/language/check_vj_gc_overhead_failure_vm_native.sh` runs the fixture on VM and
native and checks contract phrases plus `GC_OH_OK` markers.
