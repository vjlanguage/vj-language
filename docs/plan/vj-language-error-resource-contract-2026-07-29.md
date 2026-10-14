# VJ error and resource contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-FOUNDATION-008`  
**Status:** Complete

## Product decision

VJ uses two deliberately visible failure styles:

1. `throw`/`catch` is for exceptional control flow that must cross one or
   more call boundaries. The thrown value is a VJ value; a typed catch matches
   its runtime type, and a mismatched typed catch rethrows to an outer handler.
2. Returned errors are ordinary user-defined values. VJ does not add a second
   built-in `Result<T,E>` hierarchy in this foundation wave. A product may use
   an enum, tagged struct, union, or nullable return value when failure is an
   expected branch.

`defer` is the deterministic cleanup primitive. Defers run in LIFO order when
the owning lexical scope exits through normal fallthrough, `return`, loop
`break`/`continue`, a thrown exception, or a `finally` transition. A defer
body is ordinary VJ code, so the resource API itself remains explicit and
testable. Cleanup functions must be idempotent or reject a second close with a
defined result; callers must not rely on GC timing for external resources.

## Resource ownership matrix

| Resource | Product boundary | Cleanup rule |
| --- | --- | --- |
| Files and directories | `std.fs` whole-operation APIs | Each operation closes its native file before returning; no persistent file handle is exposed by this foundation surface. |
| Database connections and result sets | `std.db` integer handles | `db.close` / `db.resultFree` are explicit and may be placed in `defer`; VM destruction closes abandoned handles and result sets. |
| Sockets and servers | `std.net` server handles | `net.serverStop` is explicit; request/connection lifecycle is owned by the network backend and must not escape its callback boundary. |
| FFI libraries and contexts | `FFIContext` / `FFILibrary` C ABI | `ffi_context_destroy` and `ffi_library_close` are explicit; context destruction closes libraries it owns. |
| Locks, graphics, and external processes | library-owned handles only | No implicit language finalizer or borrow checker is promised. An owning library must expose an idempotent close/stop/release operation before the resource is product-supported. |

The last row is an intentional boundary: VJ does not claim a resource API that
does not exist. A future graphics/process/lock library must adopt this same
contract rather than inventing hidden finalization semantics.

## Executable evidence

- `tests/misc/testDeferStatementNativeContract.vj` verifies LIFO cleanup,
  nested scopes, throw, finally, and loop transfers on VM and native.
- `tests/misc/testDeferTryFinallyContract.vj` verifies nested catch/finally
  replacement throws on VM and native.
- `tests/misc/testTypedErrorAbiParityMatrix.vj` verifies string, integer, and
  boolean thrown values on VM and native.
- `tests/misc/testErrorsAndResourceCleanupContract.vj` verifies database
  cleanup on successful return, caught throw, result-set scope exit, and
  handle reuse on VM and native.
- `tests/vm/test_vm.cpp::db_resources_close_at_vm_boundary` verifies that
  abandoned VM database handles are released at `vj_vm_destroy`.
- `tests/runtime/test_ffi.cpp` covers FFI context/library destruction;
  `zig build test-ffi` passes 27/27.

Focused verification passed:

```text
zig build test-vm                 59/59
zig build test-ffi                27/27
VM/native defer and error fixtures passed
VM/native resource-cleanup fixture passed
```

## Task boundary

The task-specific outcome contract is owned by
`vj-language-task-error-contract-2026-07-29.md`. It follows this existing
error/resource policy:

- application errors returned by a task remain ordinary VJ values;
- exceptions thrown by a task preserve the original VJ thrown value and type;
- cancellation, timeout, executor admission failure, and process shutdown use
  the task library's explicit `TaskError` boundary;
- task cancellation never replaces `defer` or external-resource cleanup;
- a timeout observed by `waitFor` does not release or silently cancel the
  underlying task;
- a closed executor rejects new task admission before retaining closure or
  argument ownership;
- a running task is not forcibly interrupted by cancellation or shutdown.

The native async regression lane now also covers the cancellation/resolve race
and post-shutdown admission boundary:

```text
zig build test-async
Results: 55/55 tests passed
```

## Non-goals

- No Rust-style borrow checking or ownership inference.
- No implicit conversion of thrown values into returned error values.
- No GC-timing guarantee for files, sockets, locks, graphics, FFI libraries,
  database handles, or external processes.
- No claim that graphics/process/lock APIs are available until their owning
  library supplies the explicit lifecycle operations above.
