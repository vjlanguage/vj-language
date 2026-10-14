# VJ GC Finalizer, Pinning, Write-Barrier, and Root Verification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-025.4`  
**Status:** Verification map for the four GC mechanisms against the active
mark-sweep collector. Retention audits remain `025.1`/`025.2`. Fixtures remain
`025.3`. Unresolved ownership issues remain `025.5`.

## Scope

Verify that **finalizers, pinning, write barriers, and roots** behave as
implemented on `include/vj/gc.hpp` / `src/runtime/gc.cpp`, and record how the VM
root set relates. Product cleanup remains explicit `defer` close/`*Free`
(`019.2`/`019.3`). Hard-real-time refusal: `FOUNDATION-012`.

## Mechanism → regression map

| Mechanism | API | Product meaning | Primary regression | Also |
|---|---|---|---|---|
| Stack/temp roots | `gc_push_root` / `gc_pop_root` | Keep object alive while named | `test_gc_push_pop_root` | `test_gc_collect_preserves_rooted`, matrix |
| Global roots | `gc_add_root` / `gc_remove_root` | Long-lived C/embedder roots | `test_gc_add_remove_root` | |
| Pinning | `gc_pin` / `gc_unpin` / `gc_is_pinned` | Survive without roots until unpin | `test_gc_pin_unpin` | matrix |
| Finalizers | `gc_register_finalizer` + `GC_FLAG_FINALIZER` | Leak-safety callback on unreachable | `test_gc_finalizer` | `test_gc_finalizer_not_called_for_rooted`, matrix |
| Write barrier | `gc_write_barrier` | Incremental mark correctness (tri-color) | `test_gc_write_barrier` | matrix |
| Mark callbacks | `gc_register_mark_callback` | Trace interior refs | `test_gc_mark_references` | `test_gc_foundation_measurements` |

Consolidated owner smoke: `test_gc_finalizer_pin_barrier_roots` in
`tests/runtime/test_gc.cpp` covers root, pin, finalizer, and write-barrier in
one LT-025.4 test.

## Product vs safety

| Layer | Role |
|---|---|
| Roots / pinning | Correctness for live mutator / embedder state |
| Write barrier | Required when incremental marking is enabled (`024.1`) |
| Finalizers | Best-effort leak-safety for opaque resources (`019.3`); **not** the product close path |
| Integer slot handles | No GC finalizer; abandoned sweep at teardown (`019.3`, `025.1`) |

Forbidden: teaching finalizers as normal cleanup; claiming pin/finalizer timing
as hard latency bounds.

## VM root set (cross-check with `025.1`)

`vj_vm_collect_garbage` marks (order): value stack, call-frame closures, open
upvalues, globals, returned roots, task future roots, module constant caches,
stdlib net/collections registries, current exception chain. Those are VM-layer
roots, not `gc_push_root` entries on the C `GC*` used by `test-gc`.

## Verification

```text
python3 scripts/checks/language/check_vj_gc_finalizer_pin_barrier_roots_contract.py
zig build test-gc
```

The checker requires the map, matrix test, APIs in `gc.h`, and the product-vs-
safety boundary. Collector evidence: `zig build test-gc`.
