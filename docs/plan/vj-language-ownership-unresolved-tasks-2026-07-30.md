# VJ Unresolved Ownership Issues — Finite Follow-up Tasks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-025.5`  
**Status:** Finite owner tasks recorded from `025.1`–`025.4` (and adjacent
`024.5` / `019` boundaries). This document does not implement fixes.

## Rules

1. Each row is a **finite** future owner task with a clear acceptance shape.
2. No shims, aliases, or “temporary” public APIs are authorized here.
3. Hard-real-time / portable pause claims remain forbidden (`FOUNDATION-012`).
4. Product cleanup remains `defer` close/`*Free` (`019.2`); GC finalizers stay
   leak-safety only (`019.3`, `025.4`).

## Finite task register

| ID | Issue | Evidence | Acceptance shape |
|---|---|---|---|
| **OWN-001** | Native closure `any` parameter marshalling: `func(any)->any` closures pass a wrong/null key into `typedMapGet` while VM and `string`/`int` params work | `025.3` fixture limitation; `/tmp` repro during 025.3 | Root-cause fix in native closure call/`any` ABI; VM+native fixture with `any` key succeeds |
| **OWN-002** | No product VM suspend-checkpoint root model; `std.task` is future+pump only | `025.2` audit | If VM suspend ships, add explicit GC roots + owner task; until then do not claim coroutine suspend |
| **OWN-003** | Module constant-cache over-retention if a module unload API ships without dropping `VjModuleConstantCache` | `025.1` audit | Unload path must drop constant-cache entries; add regression when unload exists |
| **OWN-004** | Public `std.gc` control setters absent: VM object GC ≠ mark-sweep `GC*` control ABI | `024.5` | Unified control ABI across embedder/`GC*`, VM, native before any `std.gc.collect`/budget setters |
| **OWN-005** | Raw int DB/network handles are not task-captured; only typed wrappers (e.g. file) have capture records | `005.3.4.2`, `025.2` | Typed retain/release or wrapper types before task capture; no reinterpret of bare ints |
| **OWN-006** | Forgotten `typedMapFree` / `typedSetFree` / `task.close` remains a caller **C** leak until process teardown sweeps | `025.1`–`025.3` | Keep teaching `defer`; optional lints/fixtures may expand but must not invent GC finalizers for int slots |

## Explicitly not open as new syntax

- Background GC on the active mark-sweep path (`024.3`) — unsupported by policy.
- Hard frame/request SLOs from incremental budgets or finalizer timing.
- Unifying all handles into one `Resource` type without a new owner scope.

## Boundary

| Owner | Responsibility |
|---|---|
| `025.1`–`025.4` | Audits, fixtures, GC mechanism verification (complete) |
| `025.5` (this doc) | Register only |
| Future `OWN-*` tasks | Implementation + tests + evidence |

## Verification

`scripts/checks/language/check_vj_ownership_unresolved_tasks_contract.py` verifies each
`OWN-001`…`OWN-006` appears with evidence anchors and acceptance shapes, and
that `025.1`–`025.4` contracts remain present.
