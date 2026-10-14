# VJ GC Structured Export

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-023.4`  
**Status:** Stable diagnostic snapshots export as single-line JSON for
benchmarks and bug reports.

## Schema

- Id: `vj.gc.diagnostic.v1` (`VJ_GC_DIAGNOSTIC_SCHEMA`)
- Shape: one JSON object, camelCase keys matching `std.gc` getters from `023.3`
- Not a hard-real-time or pause-bound claim surface

## Surface

| Item | Path |
|---|---|
| VJ API | `std.gc.exportReport() -> string` |
| Builtin | `_gc_export_report() -> string` |
| Native symbol | `vj_gc_export_report` |
| Formatter | `vj_gc_diagnostics_format_json` in `include/vj/gc_diagnostics.hpp` |

## Rules

1. Export is read-only; GC control remains `024`.
2. Keys stay aligned with the stable diagnostic classification from `023.2`.
3. Native path exports the same schema; object-heap fields may be zero until
   native shares VM heap counters.
4. Prefer attaching `exportReport()` output to bug reports and product benches
   instead of scraping debug printers.

## Verification

`scripts/checks/language/check_vj_gc_export_report_vm_native.sh` runs
`tests/misc/testGcExportReport.vj` on VM and native.
