# VJ File System Cleanup and Platform Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-LT-011.4`  
**Status:** Contract defined; VM/native implementation evidence is owned by
`VJLANG-LT-011.5`, and the current product/parity matrix is owned by
`VJLANG-LT-011.6`.

## Contract purpose

VJ presents one filesystem model to server, game, and tool code while keeping
platform-specific operations inside the owning runtime. This document fixes
when resources close, what cleanup means, and which differences are observable.
It does not claim that the current VM/native implementation already satisfies
all of these rules.

## Resource lifecycle

### Whole-file operations

`read`, `write`, `append`, `copyFile`, and metadata operations are bounded
owner operations:

1. Validate the copied path arguments before opening anything.
2. Acquire the OS resource in the owning call.
3. Perform the operation in binary mode; VJ strings do not receive platform
   newline conversion.
4. Close the resource on every success, failure, short-read, short-write, and
   exception path.
5. Release temporary buffers and publish the result or structured error only
   after close has been attempted.

An operation never returns a borrowed `FILE*`, directory pointer, file
descriptor, `HANDLE`, or `DIR*`. A close failure is an operation failure unless
the resource was already known to be closed and the public close operation is
idempotently observing that state.

### Explicit handles

Future file and directory handles use the same state machine on VM and native:

```text
new -> opening -> live -> closing -> closed
          \-> failed -> closed
```

- `open` and `close` are owner operations; the handle is opaque and cannot be
  converted to an integer path, pointer, or platform descriptor.
- `close` transitions the handle to `closed` before releasing the OS resource,
  so re-entrant cleanup cannot release it twice.
- A second close is a successful no-op observation only if the public API
  defines idempotent close; all other operations on that handle return the
  stable `closed`/`invalidHandle` error.
- VM GC roots and native registries retain a live handle exactly once. A
  finalizer may close a leaked handle as a safety fallback, but normal code
  must close explicitly, normally through `defer`.
- Finalization must not delete user files or directories. Temporary-resource
  deletion remains explicit unless a future scoped-resource API explicitly
  owns that policy.

### Task and thread boundaries

- A task captures a handle by retaining its owner registration, not by copying
  a raw OS handle or VM pointer.
- A captured handle remains live until task completion, cancellation, or task
  close releases the capture.
- Operations from a non-owner thread are rejected or queued to the owner;
  they never directly call `fclose`, `closedir`, `CloseHandle`, or equivalent.
- VM shutdown closes admitted handles after task shutdown has stopped new
  work. Native runtime shutdown releases registry entries exactly once.
- Cleanup is safe during partially initialized or failed operations and is
  idempotent at the owner boundary.

## POSIX and Windows mapping

| Concern | POSIX | Windows | VJ-visible rule |
|---|---|---|---|
| separators | `/` | `\\` natively; `/` accepted at input where supported | `std.path` owns lexical normalization; filesystem calls receive normalized native paths. |
| text/file mode | `rb`/`wb` have no translation | binary mode prevents CRT newline translation | File bytes are preserved identically; no implicit UTF-8 or newline conversion. |
| file close | `close`/`fclose` | `CloseHandle`/CRT close | All paths attempt close; close failure is not silently discarded. |
| directory close | `closedir` | `FindClose` or equivalent | Enumeration resources close before returning an array or error. |
| rename | same-filesystem rename is atomic when the platform provides it | replacement/share rules differ | VJ promises one rename operation and no copy/delete fallback; cross-device maps to `crossDevice`. |
| permissions | portable read/write/execute bits map to mode bits | ACL/read-only representation may not express all bits | Unsupported requested bits return `unsupported`; no false POSIX guarantee. |
| temporary file | exclusive `mkstemp`-style creation | exclusive create with a non-predictable name | `tempFile` never opens a predictable or already-existing path. |
| temporary directory | exclusive `mkdtemp`-style creation | exclusive directory creation | `tempDir` returns caller-owned directory; no hidden deletion. |
| symlink/type | `stat`/`lstat` choice is explicit per API | reparse-point behavior differs | Final-symlink and traversal rules come from the path/error contracts, not host defaults. |
| sharing/locking | advisory locking is platform-specific | share modes can deny an open | Unsupported/locked access maps to `busy` or `unsupported`, never a successful fallback. |
| current directory | process-wide | process-wide | `chdir` is process-wide and must not be presented as task-local state. |

The implementation may use different syscalls, but it must produce the same
portable result, error code, and ownership transition. `nativeCode` may retain
host diagnostics without changing the portable behavior.

## Rename and durability boundary

`rename` is one filesystem operation. It must not become copy-then-delete when
devices differ, when the target is locked, or when the host lacks an atomic
primitive. VJ does not promise durable-on-disk results after process or power
failure in this task; `fsync`, `FlushFileBuffers`, atomic write replacement,
and durability levels require a separate owner contract.

`write` reports success only after bytes have been written and the handle has
been closed. It does not promise that data has reached stable storage. A later
durability API must make that stronger guarantee explicit rather than changing
the meaning of `write` silently.

## Directory enumeration and cleanup

- Enumeration returns names, not live directory-entry handles.
- `.` and `..` are never returned.
- The owner closes the directory before publishing the result.
- An enumeration failure cannot be represented as a successful partial array;
  it maps to an error or the documented convenience sentinel.
- Directory deletion is non-recursive by default. Recursive deletion and
  symlink traversal require separate explicit policies.
- Cleanup never follows a child symlink merely because its parent is being
  cleaned up.

## VM/native parity requirements

The VM and native implementations must share:

- operation names and input validation;
- close/cleanup order and idempotence;
- stable error codes and payload fields;
- temporary-resource ownership;
- directory ordering and byte-preservation behavior.

They may differ in `nativeCode`, syscall selection, and allocation strategy.
Parity is not proven by compiling both paths; it requires the same positive,
negative, close, failure, and platform-target fixtures.

## Explicitly deferred

- stream readers/writers, file locks, watchers, and descriptor duplication;
- atomic replacement and fsync/durability levels;
- recursive delete policy and full directory walking callbacks;
- ACLs, extended attributes, birth time, and platform-specific metadata;
- process-local virtual working directories;
- automatic temporary cleanup scopes.

These remain bounded owner tasks and must not be smuggled into a convenience
wrapper through host-specific behavior.
