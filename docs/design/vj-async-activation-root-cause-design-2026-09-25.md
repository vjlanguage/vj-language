# Async activation ownership proposal

Status: historical architecture proposal, reconciled against source on
2026-12-05. The proposal to make the language async activation own the full VM
continuation remains unimplemented. This note records the current boundary and
points to focused source/tests; it does not qualify performance or broad async
semantics.

## Current boundary

The VM async path still lowers async bodies through `promise.fromAsyncBody` and
uses a task Future plus `VjVMTaskCall`; that call record owns arguments, parked
values/frames, await subscription, exception/defer state, response sink, and
lifecycle status. `VjAsyncActivation` is shared lifecycle metadata, not the
continuation owner. The native path creates a language Promise and spawns a
native task/Future for ordinary bodies. It also has direct owner-start behavior
and compiler-authenticated tail-await fusion paths, so the generic task/Future
path is not unconditional.

Current owners:

- [`VjAsyncActivation`](../../include/vj/runtime/vj_async_activation.hpp)
  supplies backend/owner/resume identity and suspension counters.
- [`vm_task_impl.hpp`](../../include/vj/vm_task_impl.hpp) declares the VM task
  submission and owner-activation entry points; the VM task implementation
  source is not present in this checkout, so its internal ownership details
  are not asserted here.
- [Native Promise implementation](../../src/runtime/vj_native_promise.cpp)
  binds language Promises to task Futures and handles owner execution/tail fusion.
- [Native task runtime](../../src/runtime/vj_native_task.cpp) owns native task
  activation and resume state.
- [`test_vm.cpp`](../../tests/vm/test_vm.cpp) covers owner-activation Future
  reference handling and returned-root transfer.

## Retained decision

A future continuation-owner redesign must preserve Promise identity and
microtask order, suspended-frame and GC-root visibility, owner-thread resumption,
cancellation and cleanup, tier/deoptimization state, and the separate explicit
background-task API. It must be evaluated on the ordinary product path; fewer
records or allocations alone do not establish a speedup.

The September 2026 diagnostic and benchmark chronology cited research evidence
files that are absent from this checkout. Its measurements and causal hypotheses
are not independently verifiable here and are not repeated as current claims.
