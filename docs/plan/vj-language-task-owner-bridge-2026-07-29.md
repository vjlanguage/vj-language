# VJ VM Owner-Thread Task Bridge

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-LT-005.2`  
**Status:** Owner bridge and opaque task-creation path complete; wait/result/cancel API remains open

This document records the first executable owner path between the native async
runtime and the VJ VM. It is deliberately an implementation record, not a
claim that `std.task`, VM suspension, or the complete task GC contract exists.

## Boundary

`vj_vm_task_submit()` creates a task call owned by the `VjVM`. The call record
retains the callable and argument values through the VM's existing returned-root
set. It submits only a transport callback to the native executor.

The transport callback is `vm_task_enqueue()`. It may run on an executor
callback path, but it never calls `vj_vm_call_value()`. It transfers the call
record into the VM-owned queue. `vj_vm_task_pump()` is the only function that
drains that queue and invokes the VJ callable, and it rejects calls from any
thread other than the VM owner thread.

The bridge supports scalar and heap-backed result values. Heap results remain
rooted until the future owner releases them; non-owner release requests are
deferred to the VM owner pump. The complete cross-thread error-value and
captured-native-handle protocol remains `VJLANG-LT-005.3` through
`VJLANG-LT-005.5`.

The official VJ-facing registration exposes `std.task.pump()`,
`std.task.isOwnerThread()`, `std.task.spawn()`, and `std.task.isTask()`. `spawn`
returns a VM-managed `VJ_OBJ_TASK` object that owns one future reference; VJ
code never receives a `VjFuture*` or native pointer. Waiting, result access,
cancellation, and typed `Task<T>` behavior remain later implementation work.

## Implemented ownership rules

- A submitted callable and each heap-backed argument are rooted before native
  admission.
- Roots survive a VM GC cycle while the call is pending.
- Roots are released exactly once after invocation, cancellation, or VM
  shutdown cleanup.
- The native transport task owns the call record until it has either transferred
  it to the VM queue or been cancelled before transfer.
- The public future owns bridge errors through its explicit retain/release
  hooks.
- A non-owner thread cannot submit a VM task call.
- A native worker cannot invoke a VJ closure directly.
- VJ source can reach the owner bridge through `std.task` without a process
  global VM pointer.

## Verification

```text
zig build test-vm
Results: 72/72 tests passed

zig build
Environment check: the full build is currently blocked by Zig global-cache
permission errors in the sandbox; `zig build test-vm` compiles the modified
core and passes below.

$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTaskOwnerBridge.vj
Run Succeeded
```

The focused VM tests cover scalar completion, GC survival of pending roots,
heap-result fail-closed behavior, handle ownership, lifecycle transitions,
unsupported signatures, and rejection of non-owner submission. The VJ source
smoke also covers module import, owner-thread lookup, opaque task creation,
handle recognition, and owner pumping.

## Remaining nested work

- `VJLANG-LT-006` — add task state, waiting, result access, cancellation, and
  typed `Task<T>` behavior over the opaque handle.
