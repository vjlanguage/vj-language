# VJ Task ABI Boundary Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-LT-005.1`  
**Status:** Complete for ABI-boundary definition  
**Related contracts:** [VJ Public Task API Contract](vj-language-task-api-contract-2026-07-29.md), [VJ Task Error and Outcome Contract](vj-language-task-error-contract-2026-07-29.md), [VJ Scheduling and Resource Contract](vj-language-scheduling-resource-contract-2026-07-29.md)

This document defines how the future public VJ task module crosses the current
C ABI. It does not claim that `std.task` or VM task execution is implemented.
The boundary is deliberately strict so native worker threads cannot touch
VM-owned state unsafely.

## 1. Ownership domains

There are three distinct ownership domains:

| Domain | Owner | Allowed operation |
|---|---|---|
| VJ VM value | The owning `VjVM` and its GC | Read or invoke on the VM's execution thread. Values are represented by `VjValue`; heap values remain GC-managed objects. |
| Native task runtime | `VjAsyncExecutor`, `VjAsyncTask`, and `VjFuture` | Schedule C-owned callbacks, store opaque result bits, coordinate completion, cancellation, timeout, and shutdown. It does not inspect VJ object payloads. |
| Public VJ task handle | The VJ runtime/task module | Own an opaque reference to a task and expose typed state/result operations. VJ code never receives a raw `VjAsyncTask*`, `VjFuture*`, or integer pointer. |

The domains may exchange an explicitly owned bridge record, but never borrow a
pointer across a lifetime boundary without an owner hook.

## 2. Value mapping

`VjValue` is a 64-bit NaN-boxed value. The existing native future result slot
is `uint64_t`, so the first ABI mapping is:

```text
VJ scalar or VM-owned payload -> VjValue.bits -> uint64_t future payload
uint64_t future payload -> VjValue.bits -> VJ result
```

The native runtime must treat the bits as opaque. It must not cast them to a C
integer, dereference the payload, infer a tag, or reconstruct a VJ object on a
worker thread. For heap-backed values, the VM-side bridge owns the `VjValue`
reference and supplies retain/release/mark behavior appropriate to the VM.

The transport is lossless for all bit patterns. Type checking, object access,
and conversion happen only at the VM boundary.

## 3. Closure mapping

A public `Task<T>` closure is represented at the boundary by an owned bridge
record containing:

- the owning `VjVM*`;
- the callable `VjValue`;
- captured argument values, if the selected API needs them;
- an explicit retain/release owner for each heap-backed value;
- a task identity and source metadata snapshot when available;
- a completion sink that resolves or rejects the native future.

The native executor must not call `vj_vm_call_value` from a worker thread.
`VjVM`, its stack, exception state, GC, and bytecode interpreter are currently
thread-confined. The owning runtime path in `VJLANG-LT-005.2` must marshal the
bridge back to the VM owner thread or use a VM-owned polling queue. A design
that invokes a VJ closure directly on a thread-pool worker fails this contract.

Closure capture is an owned reference, not a raw pointer copied into
`VjAsyncTask.arg`. Releasing a public task handle does not release the capture
until the task reaches a terminal state and the bridge is destroyed.

## 4. Error mapping

The current native future stores `void* error`, which is sufficient for host
error pointers but is not by itself a VJ exception boundary. The VM bridge must
store an explicit error record containing:

- the original thrown `VjValue`, when a VJ value was thrown;
- the runtime exception kind and message;
- source file/line/column only when captured by the task;
- the native cause, when the failure originated below the VM;
- retain/release hooks for every heap-backed field.

Waiting on a public task rethrows the original VJ value according to the error
contract. Cancellation, timeout, closed-executor, process-shutdown, and
executor-failure outcomes map to the library-owned `TaskError` type. An
ordinary application error returned as a VJ value is transported as success,
not converted into a runtime failure.

## 5. Handle and lifecycle mapping

The public handle owns one reference to the native task/future bridge. Copying
the VJ handle retains that reference; dropping it releases the reference and
does not cancel work. The bridge keeps its closure, captured values, result,
error, and executor ownership live until all required references are released.

The state mapping is:

| Public state | Native state/evidence |
|---|---|
| `Pending` | Created or queued task; future is pending. |
| `Running` | Native task callback has started. |
| `Ready` | Future is resolved with opaque `VjValue.bits`. |
| `Failed` | Future is rejected with an owned bridge error record. |
| `Cancelled` | Future is terminally cancelled before callback start, or queued work is removed during shutdown. |
| `Closed` | Public handle reference is gone; underlying work may still be live through other owners. |

Cancellation and timeout do not permit the VM bridge to free a running closure
or interrupt a worker callback. Shutdown rejects new admission, cancels queued
work, and lets running work finish under the scheduling contract.

## 6. Unsupported boundary shapes

The first bridge rejects, with an explicit diagnostic, all of the following:

- direct execution of a VJ closure on a native worker thread;
- raw `VjObj*`, `VjClosure*`, `VjRuntimeException*`, or `VjVM*` stored as an
  unowned task argument;
- conversion of an opaque `VjValue.bits` payload into a guessed C type;
- callback signatures that cannot declare value/error ownership;
- a task handle represented in VJ source as an integer or raw native pointer;
- a VJ task result released without the owning VM bridge or handle reference.

These are failed-closed cases, not compatibility paths.

## 7. Verification

`tests/runtime/test_async.cpp` verifies that representative VJ scalar value
bit patterns survive the native future transport without reinterpretation.
The focused runtime command is:

```text
zig build test-async
Results: 61/61 tests passed
```

The native compiled-runtime ownership regression also passes:

```text
zig build test-native-runtime-strings
Results: 322 total, 322 passed, 0 failed
```

That suite exercises async payload ownership, closure capture lifetime,
returned/error roots, nested aggregate storage, and cleanup re-entry. The
runtime now serializes cleanup re-entry and tracks late children attached to a
rooted aggregate as inherited root counts without creating false top-level
owners.

The test proves payload preservation only. It does not claim VM closure
execution, GC rooting, VJ exception rethrow, or a public `std.task` module;
those are the owning implementation items `VJLANG-LT-005.2` through
`VJLANG-LT-005.5` and later VM tasks.
