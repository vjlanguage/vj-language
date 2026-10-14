# VJ GC Incremental Budgets and Manual Collection

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-024.1`  
**Status:** Product control definitions for incremental budgets and manual
collection on the active mark-sweep GC path.

## Scope

Define what incremental budgets and manual collection mean as **control**
surfaces (not diagnostics). Observability remains `VJLANG-LT-023.*`. Memory
limits / allocation failure are `024.2`. Background collection is `024.3`.
Server/game/tool appropriateness is `024.4`. Executable regression coverage of
each supported control is `024.5`.

Authority for hard-real-time refusal: `FOUNDATION-012` /
`docs/plan/vj-language-gc-realtime-contract-2026-07-29.md`.

## Active collector path

The product baseline collector is mark-sweep (`include/vj/gc.hpp`,
`src/runtime/gc.cpp`). GenGC remains non-default; its knobs are out of scope
until it is the active path.

Default `GC_DEFAULT_CONFIG` today:

| Knob | Default | Meaning |
|---|---|---|
| `incremental_enabled` | `false` | Automatic path uses stop-the-world `gc_collect` |
| `incremental_step_size` | `100` objects | Work units per `gc_step` when incremental |
| `incremental_time_budget_us` | `1000` µs | Cap for `gc_step_timed` (`0` = unlimited) |
| `gc_threshold` | `256 KiB` | Heap growth trigger for `gc_maybe_collect` |

Defaults are host implementation values, not portable latency SLOs.

## Manual collection (defined)

| Control | C API | Product meaning |
|---|---|---|
| Full collect | `gc_collect` | Run one complete stop-the-world cycle now |
| Conditional collect | `gc_maybe_collect` | Collect only if heap ≥ next threshold; uses incremental step path when enabled |
| Finish in-progress | `gc_finish_cycle` | Complete any incremental cycle immediately (STW drain) |

Rules:

1. Manual full collect is always stop-the-world for the active cycle completion.
2. Manual collect must not be required for correctness of ordinary mutators;
   automatic `gc_maybe_collect` remains the default pressure valve.
3. Calling collect while already collecting finishes or continues the active
   cycle per the C API above; it must not create a second concurrent collector.
4. Manual collect is a **control**, not a diagnostic. Pause times may be read
   afterward via `023` metrics; collect itself does not promise a bound.

## Incremental budgets (defined)

| Budget | Config field | Enforcement API | Product meaning |
|---|---|---|---|
| Object step budget | `incremental_step_size` | `gc_step` | Max objects processed in one incremental step |
| Time budget | `incremental_time_budget_us` | `gc_step_timed` | Soft cap on wall time spent in one timed step burst |
| Enable switch | `incremental_enabled` | `gc_maybe_collect` / `gc_start_incremental` | Whether automatic pressure uses incremental steps |

Rules:

1. Budgets apply only when incremental collection is enabled and a cycle is in
   progress (`gc_is_collecting` / non-`GC_PHASE_IDLE`).
2. `incremental_time_budget_us == 0` means no time cap for `gc_step_timed`;
   object step size still applies inside each `gc_step`.
3. Budgets are cooperative soft limits for spreading work across mutator turns.
   They are **not** hard-real-time frame guarantees.
4. Write barriers remain mandatory for incremental correctness while marking;
   that is an internal runtime requirement, not a VJ source-level control.
5. `gc_start_incremental` begins a cycle; `gc_step` / `gc_step_timed` advance
   it; `gc_finish_cycle` abandons incremental pacing and completes STW.

## Boundary to adjacent owners

| Owner | Responsibility |
|---|---|
| `023.*` | Read-only heap/pause/root/export diagnostics |
| `024.1` (this doc) | Define budgets + manual collect semantics |
| `024.2` | `max_heap_size` / allocation-failure behavior |
| `024.3` | Background / concurrent collection policy (if any) |
| `024.4` | Which of these controls are appropriate for servers, games, tools |
| `024.5` | Regression tests for each **supported** public control |
| `FOUNDATION-012` | Forbids claiming hard pause bounds from any budget |

## Public VJ surface status

`stdlib/std/gc.vj` today exposes diagnostics only (`023`). A camelCase VJ
control API (for example `collect()`, `step()`, budget setters) is **not**
shipped by this task. `024.4`/`024.5` decide and test the product-facing
subset. Until then, the C APIs in `include/vj/gc.hpp` are the defined control
contract for embedders and runtime owners.

## Forbidden claims

1. Treating `incremental_time_budget_us` as a hard frame or tail-latency bound.
2. Claiming incremental mode is default-on for all products.
3. Mixing GenGC nursery/major knobs into this active-path contract.
4. Using diagnostics (`exportReport`, metric getters) as collection controls.

## Verification

`scripts/checks/language/check_vj_gc_control_budgets_manual_contract.py` verifies this contract
names the active APIs, defaults, budgets, manual collect operations, adjacent
owners, and forbidden hard-real-time claims. Focused collector evidence remains
`zig build test-gc` from `FOUNDATION-012`.
