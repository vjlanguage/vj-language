# VJ Task Result and GC Ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-LT-005.3`  
**Status:** Result roots, original VJ error values, and VM-managed file capture records implemented; raw handle ownership remains explicit

## Implemented boundary

The VM task bridge now transfers heap-backed result values through the native
future without exposing a raw pointer or treating the value bits as a native
object. The result returned by `vj_vm_call_value()` is already present in the
VM returned-root set; the task runtime records one future-result owner for it
before resolving the promise.

`VjFuture` now has an owner finalizer that runs exactly once when its final
reference is released, including pending and cancelled futures. The VM task
runtime uses that hook to keep its shared owner context alive until every
future reference is gone.

If a future is released on the VM owner thread, its heap result root is removed
immediately. If it is released on another thread, the value bits are added to a
VM-owned deferred-release queue. `vj_vm_task_pump()` drains that queue and
performs `vj_vm_release_returned_value()` on the owner thread. VM destruction
detaches the runtime, releases all remaining task result roots while the VM is
still valid, and lets later future releases safely finish the detached owner
context without touching the destroyed VM.

## Explicit limits

- VM-managed file wrapper captures now have an explicit task record whose
  wrapper root owns the underlying file; the record never invents close.
- Raw socket, database, and native-runtime integer handles do not yet have a
  typed task retain/release contract and are explicitly not reinterpreted as
  task-owned resources.
- The bridge does not yet expose a VJ `Task<T>` object or `spawn()` function.
- Suspended VM frames and arbitrary captured native handles remain later
  ownership tasks.

## Verification

```text
zig build test-vm
Results: 65/65 tests passed

zig build
Results: Build Succeeded

zig build test-async
Results: 61/61 tests passed

zig build
Build Succeeded
```

The VM regressions cover a heap result and an original thrown VJ array value,
both released from a worker thread and finally removed by the owner-thread
pump. Existing async tests confirm that the new future owner finalizer does
not change ordinary future, cancellation, combinator, or executor ownership
behavior.
