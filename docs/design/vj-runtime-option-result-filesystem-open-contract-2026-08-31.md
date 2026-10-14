# VJ Runtime `Option`/`Result` Filesystem Open Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.openResult(path, mode)` to the canonical
filesystem Result boundary while keeping the legacy nullable `open` API
separate for callers that have not migrated.

## Public contract

`std.fs.openResult(path: string, mode: string) -> Result<any, object>` returns
`Result::Ok(handle)` after the file handle is opened. The handle remains owned
by the caller and must be closed with `std.fs.close`. Empty paths return
`Result::Err` with `code = "invalidPath"`; unsupported modes return
`code = "invalidMode"`; open and handle-allocation failures preserve the
structured filesystem `IOError` as `Result::Err(error)`.

## Owning implementation

The VM checked binding opens and wraps the `VjFile` directly, while the native
checked binding opens and registers the native filesystem handle directly.
Neither path calls the legacy `_fs_open` builtin or infers an error from a
null/zero sentinel. VM handles and native ABI handles retain their existing
representations; the public Result payload is the opened handle in either
lane.

## Evidence

`tests/misc/testFsOpenResult.vj` covers a real temporary file, `r+` opening,
handle classification, and explicit close. The negative fixture covers a
missing path and an unsupported mode with stable error fields. The focused
checker runs both fixtures through source-backed VM and separately built
native executables.
