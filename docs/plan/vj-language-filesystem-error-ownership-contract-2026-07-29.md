# VJ File System Error and Resource Ownership Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-LT-011.3.3`  
**Status:** Contract defined and the bounded VM/native checked wrapper surface
is implemented. Product and parity evidence is owned by `VJLANG-LT-011.6`.

## Existing runtime boundary

VJ already has `VJ_EXCEPTION_IO_ERROR`, `VjRuntimeException` with an optional
original VJ payload, and `try`/`catch`/`defer`. The filesystem implementation
currently collapses most failures into `false`, `""`, an empty array, or `-1`.
This contract does not invent a second exception mechanism and does not use a
global `lastError`, which would be racy across tasks and easy to overwrite
between operations.

## Canonical filesystem error record

Every filesystem owner operation must first produce an internal error record
with owned copies of these fields before a public wrapper chooses its result
shape:

| Field | Type | Rule |
|---|---|---|
| `domain` | string | Always `"fs"`. |
| `code` | string | One stable VJ code from the table below; never a platform errno name. |
| `operation` | string | The attempted operation, such as `read`, `write`, `listDir`, or `tempFile`. |
| `path` | string | The primary caller path, copied at the call boundary; empty only when no path exists. |
| `otherPath` | string | The second path for copy/rename/join-like operations; empty otherwise. |
| `message` | string | Human-readable diagnostic; not used for program branching. |
| `nativeCode` | int | Optional platform diagnostic; never required for portable handling. |

The record owns its strings. It never stores a borrowed VJ string pointer,
`errno` pointer, stack buffer, or OS handle. A failed operation produces one
record and does not overwrite a record belonging to another operation, task, or
thread.

## Stable error codes

The portable code set is intentionally small:

| Code | Meaning |
|---|---|
| `invalidPath` | NUL, malformed path, or path-length violation. |
| `notFound` | The requested path or required parent does not exist. |
| `alreadyExists` | Creation was requested but the target already exists. |
| `permissionDenied` | The operation is not permitted. |
| `notDirectory` | A directory was required but a non-directory component was found. |
| `isDirectory` | A regular-file operation received a directory. |
| `notEmpty` | Non-recursive directory deletion found entries. |
| `invalidHandle` | A supplied resource handle is unknown or already closed. |
| `closed` | The resource was closed before this operation. |
| `crossDevice` | An operation such as rename cannot cross filesystem devices. |
| `tooLarge` | Input, output, or metadata exceeds the supported bound. |
| `outOfSpace` | The platform cannot allocate the requested storage. |
| `unsupported` | The target platform cannot represent the requested operation. |
| `busy` | The resource is temporarily unavailable or locked. |
| `io` | An otherwise uncategorized I/O failure. |
| `outOfMemory` | VJ or native allocation failed while forming the result/error. |

Platform `errno`, Win32, or filesystem-specific values may be retained in
`nativeCode` for diagnostics, but they must map to one of these stable codes
before crossing the VJ boundary.

## Public transport rules

There are two deliberate public behaviors:

1. Existing convenience functions such as `std.fs.read` and `std.fs.write`
   keep their current sentinel result shapes for the compatibility surface.
   Their owning VM/native implementation must still create the canonical
   internal record so future diagnostics and checked wrappers have one source
   of truth.
2. A checked filesystem operation propagates the record as a VJ exception with
   type `VJ_EXCEPTION_IO_ERROR` and an owned object payload containing
   `domain`, `code`, `operation`, `path`, `otherPath`, and `message`. Catching
   the exception receives the payload; message text is for humans only.

The implemented checked surface is `readChecked`, `writeChecked`,
`listDirChecked`, `mkdirAllChecked`, `deleteChecked`, `permissionsChecked`,
`setPermissionsChecked`, `tempFileChecked`, and `tempDirChecked`. Checked
operations must not return a sentinel on failure and then also throw:
one failure has one transport. They must not throw a raw native pointer,
`errno`, or an arbitrary platform object. The checked API names and exact
surface are implementation work, but this error shape is fixed now so VM and
native paths cannot diverge.

There is no process-global or VM-global `lastError` API. Error state belongs to
the operation result or the exception value, making nested calls, tasks, and
concurrent native operations independent.

## Resource ownership

The first whole-file convenience APIs own their native resources internally:

- open, read/write, and close happen inside one owner operation;
- a returned string or boolean contains no borrowed file descriptor;
- every early-return path closes the resource exactly once;
- a partial read/write or close failure is failure, never success;
- a failed operation releases its temporary buffers and error record exactly
  once.

Future explicit file and directory handles follow this state machine:

```text
new -> open -> live -> close -> closed
              \-> error -> closed
```

- A handle is opaque and owner-registered; VJ never receives a raw pointer or
  platform descriptor.
- `close` is explicit, idempotent at the boundary, and invalidates the handle
  before releasing the underlying OS resource.
- Operations on a closed or unknown handle return `invalidHandle` or `closed`;
  they never reopen or silently substitute a new resource.
- VM handles are traced/rooted while live. Native handles use an independent
  registry and do not reuse VM object addresses.
- GC finalization is a leak-safety fallback, not the normal ownership protocol;
  callers must close handles explicitly, normally with `defer`.
- A task capturing a handle retains the owner registration until the task is
  completed, cancelled, or closed. Cross-thread operations are rejected unless
  the owning runtime explicitly provides a safe owner-queue operation.
- Error payloads do not own or close the failed operation's handle. The handle
  owner remains responsible for cleanup after observing the error.

Temporary resources follow the same rule: `tempFile` and `tempDir` return
caller-owned resources, never install hidden process-exit cleanup, and never
become GC-owned merely because the returned path string becomes unreachable.

## Forbidden substitutions

The implementation must not:

- add a global `lastError` slot;
- silently retry a failed rename as copy-then-delete;
- turn permission, traversal, invalid-path, or close failures into success;
- retain borrowed VJ string memory in an asynchronous/native operation;
- use GC timing as a file-close guarantee;
- make VM and native paths expose different error codes or payload fields.

Resource cleanup, platform-specific mapping, and actual checked wrappers are
separate owner tasks. This document freezes their shared boundary without
claiming those implementations already exist.
