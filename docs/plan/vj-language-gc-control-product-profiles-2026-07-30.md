# VJ GC Control Appropriateness for Servers, Games, and Tools

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-024.4`  
**Status:** Product-profile matrix for which GC **controls** each product shape
may rely on. Semantics remain owned by `024.1`–`024.3`; diagnostics by `023.*`.

## Scope

Select appropriateness, not invent new collector modes. Regression tests for
each **supported** control are `024.5`. Hard-real-time refusal:
`FOUNDATION-012`. Product fixtures: `docs/plan/vj-language-product-validation-2026-07-29.md`
(server / game / tool shapes).

## Product shapes

| Shape | Representative intent |
|---|---|
| Server | Long-lived process, request or connection latency soft goals |
| Game | Update/render loop, soft frame pacing, load-screen transitions |
| Tool | CLI / batch / compiler-style work, throughput over pause shape |

Web is not the design center. Appropriateness is about GC controls, not
framework APIs.

## Control matrix

Legend: **Default** = leave host defaults; **OK** = appropriate when needed;
**Prefer** = recommended when pause shape matters; **Avoid** = not for this
shape's ordinary code; **Forbidden** = must not be assumed or exposed as if
supported.

| Control | Owner | Server | Game | Tool | Notes |
|---|---|---|---|---|---|
| Automatic pressure (`gc_maybe_collect`) | `024.1` | Default | Default | Default | Always on for ordinary mutators |
| Stop-the-world full collect (`gc_collect`) | `024.1` | OK | OK at load / scene boundaries | OK | Not a per-request / per-frame habit |
| Finish incremental cycle (`gc_finish_cycle`) | `024.1` | OK | OK before hard sync points | OK | Completes as STW drain |
| Incremental enable + step/time budgets | `024.1` | Prefer for soft latency | Prefer for soft frame pacing | Avoid unless pauses hurt | Soft budgets only; not hard RT |
| GC heap ceiling (`max_heap_size`) | `024.2` | OK for isolation / caps | OK with care | OK for batch caps | Fail-null after one collect retry |
| Process RSS limit (`vj_memory_set_limit`) | host | OK as ops/host guard | Avoid in-engine | OK for CI sandbox | Not a `std.gc` control; not GC OOM |
| Background / concurrent GC | `024.3` | Forbidden | Forbidden | Forbidden | Unsupported on active path |
| Read-only diagnostics / export | `023.*` | Prefer | Prefer | Prefer | Already public via `stdlib/std/gc.vj` |

## Profile rules

### Server

1. Keep automatic collection; do not require callers to `gc_collect` for
   correctness.
2. Prefer incremental budgets when soft request/connection pause shape matters;
   never advertise hard latency SLOs from those budgets.
3. Use `max_heap_size` for product heap isolation; translate fail-null at the
   embedder/VM boundary into a language error — do not equate with RSS kill.
4. Manual STW collect is for idle, maintenance, or shutdown windows, not the
   hot path of every request.
5. Do not ship or document a background GC switch.

### Game

1. Prefer incremental collection when soft frame pacing matters; treat budgets
   as cooperative mutator work, not frame deadlines.
2. Prefer manual full collect (or `gc_finish_cycle`) at load screens, scene
   transitions, or other non-interactive boundaries — not inside the tight
   update tick as a correctness requirement.
3. Heap ceilings are optional; if used, handle fail-null without claiming
   portable console-memory SLOs.
4. Process RSS kill must not be the in-engine GC strategy.
5. Background GC remains forbidden; diagnostics guide tuning.

### Tool

1. Default stop-the-world automatic collection is appropriate.
2. Incremental controls are usually unnecessary; enable only when measured
   pauses harm interactive tooling.
3. Manual collect after large bulk phases is OK; not required for correctness.
4. Heap ceiling and host RSS limits are appropriate for batch / CI containment.
5. Prefer diagnostics/export for benchmark and bug reports.

## Public VJ surface decision

| Surface | Status after `024.4` |
|---|---|
| `std.gc` diagnostics (`metric`, helpers, `exportReport`) | Supported / already shipped (`023`) |
| `std.gc` control setters (incremental, manual collect, heap ceiling) | Deferred to `024.5` for regression evidence; public setters stay closed until a unified VM/native/`GC*` control ABI exists (see `024.5`) |
| Background enable API | Never on active path (`024.3`) |
| Process RSS limit via `std.gc` | Never; host/ops only |

`024.5` must add focused regression coverage for each control marked supported
for at least one product shape above (automatic path evidence already in
`test-gc`; public VJ controls only when implemented without shims). Until
`024.5`, embedders may use the C APIs in `include/vj/gc.hpp` under this matrix.

## Boundary to adjacent owners

| Owner | Responsibility |
|---|---|
| `024.1` | Budget / manual collect semantics |
| `024.2` | Heap ceiling / fail-null |
| `024.3` | No background collector |
| `024.4` (this doc) | Server / game / tool appropriateness |
| `024.5` | Regression tests (+ any public control surfacing) |
| `FOUNDATION-012` | Forbids hard-real-time claims |
| `FOUNDATION-014` | Product fixture shapes |

## Forbidden claims

1. Claiming one GC control profile is required for all product shapes.
2. Treating incremental budgets as hard frame or request SLOs.
3. Exposing RSS kill as a `std.gc` heap-limit API.
4. Documenting background/concurrent GC as available for servers, games, or tools.
5. Requiring manual `gc_collect` for ordinary mutator correctness.

## Verification

`scripts/checks/language/check_vj_gc_control_product_profiles_contract.py` verifies this matrix
against the prior `024.1`–`024.3` contracts, `stdlib/std/gc.vj` diagnostic-only
status, and forbidden claims. Collector evidence remains `zig build test-gc`.
