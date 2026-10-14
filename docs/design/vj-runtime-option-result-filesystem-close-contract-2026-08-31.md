# VJ Runtime `Option`/`Result` Filesystem Close Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.closeResult(handle)` to the canonical filesystem
Result boundary while keeping the legacy boolean `close` API separate.

## Public contract

`std.fs.closeResult(handle: any) -> Result<bool, object>` returns
`Result::Ok(true)` for an open file or directory handle and for an already
closed handle. A value that is not a filesystem handle returns
`Result::Err(error)` with `code = "invalidHandle"` and operation `"close"`.

## Owning implementation

The VM checked binding closes the owned file or directory directly and keeps
the existing idempotent close behavior. The native checked binding performs
the same operation under the native filesystem handle owner lock. Neither
path calls the legacy boolean builtin or infers a structured error from
`false`.

## Evidence

`tests/misc/testFsCloseResult.vj` covers file close, repeated close, directory
close, and cleanup. The negative fixture covers a non-handle value and requires
the stable `fs/close/invalidHandle` payload. The focused checker runs both
fixtures through source-backed VM and separately built native executables.
