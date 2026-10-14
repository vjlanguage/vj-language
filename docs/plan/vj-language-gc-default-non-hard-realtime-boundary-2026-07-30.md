# VJ GC-Default and Non-Hard-Real-Time Boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-027.3`  
**Status:** Stage Three acceptance statement for the GC-default product path
and the hard refusal of hard-real-time guarantees. Complements `026.5` (perf
gate claim wall) and `FOUNDATION-012`.

## Stage Three exit goal (restated)

> Developers can measure and control runtime behavior without VJ claiming
> unsupported hard-real-time guarantees.

## GC default

| Fact | Statement |
|---|---|
| Active collector | mark-sweep `GC` via `include/vj/gc.hpp` / `gc_create` |
| Not default | Generational `GenGC` (present, not the product default) |
| Public diagnostics | `std.gc` read-only metrics and `exportReport()` |
| Public controls | Not exposed as a VJ control plane in `std.gc`; C config / `024` profiles |

Product code that needs lower latency must use measurement (`std.gc`, product
benches) and documented control boundaries (`024`), not assume bounded pauses.

## Non-hard-real-time boundary

VJ does not provide:

1. Hard pause or frame-time bounds for GC cycles.
2. Soft-real-time SLAs derived from `lastGcTimeUs` / `totalGcTimeUs`.
3. A promise that incremental mode meets a deadline.
4. A claim that games or audio paths are hard-real-time safe by default.
5. Portability of observed pause times across hosts or build modes.

These refusals are permanent for Stage Three acceptance unless a future owner
task introduces an explicitly non-default, separately verified collector mode
with its own evidence — not by reinterpreting current diagnostics.

## Relationship to other owners

| Owner | Role |
|---|---|
| `FOUNDATION-012` | Original GC realtime contract |
| `023.*` | Observability surface |
| `024.*` | Control boundaries and product profiles |
| `026.5` | Perf **gate** observation vs claim wall |
| `027.3` (this doc) | Stage Three acceptance boundary statement |
| `027.2` | Public reference linking this boundary |

## How products should talk about latency

Allowed:

```text
Observed lastGcTimeUs=<n> on hostOs=<…> hostArch=<…> buildMode=<…>
GC remains default; no hard-real-time pause bound is claimed.
```

Forbidden:

```text
VJ GC pause is bounded to <N> ms
VJ is hard-real-time / soft-real-time guaranteed for games
```

## Verification

```text
python3 scripts/checks/language/check_vj_gc_default_non_hard_realtime_boundary_contract.py
```
