# VJ GC Memory Limits and Allocation-Failure Behavior

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-024.2`  
**Status:** Product control definitions for heap limits and allocation failure
on the active mark-sweep GC path.

## Scope

Define how heap ceilings and failed allocations behave as **controls** (not
diagnostics). Incremental budgets / manual collect remain `024.1`. Background
collection is `024.3`. Product-profile selection is `024.4`. Regression tests
for supported public controls are `024.5`. Observability remains `023.*`.

Hard-real-time refusal authority: `FOUNDATION-012`.

## Active path

Baseline allocator/collector: `include/vj/gc.hpp` / `src/runtime/gc.cpp`.
Default `max_heap_size` is `0` (unlimited). GenGC heap ceilings are out of
scope until GenGC is the default path.

## Heap limit (defined)

| Control | Config / API | Product meaning |
|---|---|---|
| GC heap ceiling | `GCConfig.max_heap_size` | Soft product heap cap in bytes; `0` = unlimited |
| Pre-alloc pressure | `gc_maybe_collect` / stress collect | Attempt reclaim before growing |
| Limit check | `gc_alloc` / `gc_alloc_flags` | Reject when `current + request > max` after one full collect |

Rules:

1. `max_heap_size == 0` disables the GC heap ceiling.
2. When the ceiling would be exceeded, the collector runs one full
   `gc_collect` and re-checks; if still over, allocation fails.
3. The ceiling is measured against `GCStats.current_heap_size` plus the
   requested object total (header + payload), not against process RSS.
4. Hitting the ceiling is not a hard-real-time event and does not imply a
   portable latency bound.

## Allocation-failure behavior (defined)

| Failure source | Behavior |
|---|---|
| GC heap ceiling still exceeded after collect | `gc_alloc` / `gc_alloc_flags` return `NULL` |
| Underlying `vj_alloc` returns null | Propagate `NULL` |
| `gc_create` cannot allocate collector state | Return `NULL` |

Rules:

1. GC object allocation failure is **fail-null**: return `NULL`, do not abort
   inside `gc_alloc` solely for the heap-ceiling case.
2. Callers (VM value heap, embedders) own translation of `NULL` into a language
   error, panic, or host recovery. That translation is not redefined here;
   `024.4`/`024.5` decide any public VJ control/error surface.
3. Diagnostics (`023`) may observe heap size after a failure attempt but must
   not be used as the failure signal.
4. Allocation failure must not leave a partially linked GC object in the
   collector's object list.

## Separate process memory limit (not this control)

`vj_memory_set_limit` / `vj_memory_check_limit` (`include/vj/memory.hpp`) are a
**process RSS** policy that may terminate the process. They are host/process
guards, not the GC heap-ceiling contract:

| Mechanism | Metric | On exceed |
|---|---|---|
| `max_heap_size` | GC-managed heap bytes | `NULL` from `gc_alloc` |
| `vj_memory_set_limit` | Process RSS | Process termination check |

Products must not treat RSS kill as synonymous with GC OOM. `024.4` may choose
whether either control is appropriate for servers, games, or tools.

## Boundary to adjacent owners

| Owner | Responsibility |
|---|---|
| `023.*` | Read-only heap/export diagnostics |
| `024.1` | Incremental budgets + manual collect |
| `024.2` (this doc) | Heap ceiling + GC alloc failure semantics |
| `024.3` | Background collection policy |
| `024.4` | Which limits/failure modes products should expose |
| `024.5` | Regression tests for supported public controls |
| `FOUNDATION-012` | Forbids hard pause claims from limit pressure |

## Public VJ surface status

No new `std.gc` setters for heap limits are shipped by this task. The defined
contract is the C `GCConfig.max_heap_size` + `NULL` failure path. Focused
collector evidence: `test_gc_heap_limit` in `zig build test-gc`.

## Forbidden claims

1. Equating `max_heap_size` with process RSS limits.
2. Claiming unlimited default heap is a portability or safety guarantee.
3. Treating allocation failure as a hard-real-time scheduling signal.
4. Shipping GenGC-only limit fields as the active product ABI.

## Verification

`scripts/checks/language/check_vj_gc_memory_limits_failure_contract.py` verifies this contract
against `include/vj/gc.hpp`, the fail-null rules, the RSS-limit separation, and
forbidden claims. Collector evidence remains `zig build test-gc`.
