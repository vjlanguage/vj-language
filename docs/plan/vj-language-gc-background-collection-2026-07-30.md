# VJ GC Background Collection Policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-024.3`  
**Status:** Product policy for background / concurrent collection on the
active mark-sweep GC path.

## Scope

Define whether collection may run off the mutator thread. Incremental budgets
and manual collect are `024.1`. Heap limits / fail-null alloc are `024.2`.
Product-profile selection is `024.4`. Regression tests for supported public
controls are `024.5`. Diagnostics remain `023.*`.

Hard-real-time refusal: `FOUNDATION-012`.

## Active-path policy (defined)

**The active mark-sweep collector does not run a background GC thread.**

| Mode | Where it runs | Product status |
|---|---|---|
| Stop-the-world `gc_collect` | Mutator / calling thread | Supported (default automatic path) |
| Incremental `gc_start_incremental` + `gc_step` / `gc_step_timed` | Mutator / calling thread, cooperative | Supported when `incremental_enabled` |
| Background / helper-thread collection | Separate GC worker | **Not supported** on the active path |
| Concurrent marking with mutator races | Parallel workers | **Not supported** on the active path |

Rules:

1. Automatic pressure (`gc_maybe_collect`) either STW-collects or advances an
   incremental cycle on the **same thread** that allocated; it does not spawn
   a collector thread.
2. Incremental collection is **mutator-cooperative**, not background. Budgets
   from `024.1` bound work per mutator turn, not work on a GC daemon.
3. There is no public or internal API on `include/vj/gc.hpp` to start, stop, or
   join a background collector for the active path.
4. Absence of background collection is intentional product policy for the
   current collector, not an undocumented gap to paper over with shims.

## Non-default GenGC knobs (deferred)

`include/vj/gen_gc.hpp` exposes `concurrent_marking` / `concurrent_workers`.
Default GenGC config keeps concurrent marking off (`concurrent_marking=false`,
`concurrent_workers=0`). Those fields are **not** part of the active product
control ABI until GenGC is the default collector and a later owner task
promotes them.

## Future background collection

If a background collector is later required, it needs a new finite owner task
that defines:

1. thread ownership and shutdown;
2. safepoint / write-barrier interaction with the mutator;
3. interaction with `024.1` budgets and `024.2` heap limits;
4. product appropriateness under `024.4`.

Until that task exists, products must not assume background GC.

## Boundary to adjacent owners

| Owner | Responsibility |
|---|---|
| `024.1` | Mutator-side incremental budgets + manual collect |
| `024.2` | Heap ceiling + fail-null alloc |
| `024.3` (this doc) | Background / concurrent policy (none on active path) |
| `024.4` | Which controls servers/games/tools should use |
| `024.5` | Tests for supported public controls |
| `FOUNDATION-012` | Forbids hard pause claims from any collection mode |

## Public VJ surface status

No `std.gc` background enable/disable API is shipped. Diagnostics may report
`isCollecting` while a mutator-driven cycle is active; that is not a
background-worker status bit.

## Forbidden claims

1. Claiming the active path has concurrent or background GC today.
2. Treating GenGC `concurrent_marking` as a shipped product control.
3. Equating incremental (mutator-cooperative) with background (helper thread).
4. Promising that enabling incremental removes all mutator pauses.

## Verification

`scripts/checks/language/check_vj_gc_background_collection_contract.py` verifies this policy
against `include/vj/gc.hpp` (no background worker API), the mutator-cooperative
incremental distinction, GenGC deferral, and forbidden claims. Collector
evidence remains `zig build test-gc`.
