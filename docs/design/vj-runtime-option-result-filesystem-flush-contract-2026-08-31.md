# VJ Runtime `Option`/`Result` Filesystem Flush Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.flushResult(file)` to the canonical filesystem
Result boundary while keeping the legacy boolean `flush` API separate.

## Public contract

`std.fs.flushResult(file: any) -> Result<bool, object>` returns
`Result::Ok(true)` after a valid open file handle is flushed. Invalid, closed,
or wrong-kind handles return `Result::Err(error)` with `domain = "fs"`,
`operation = "flush"`, and `code = "invalidHandle"`. An underlying flush
failure preserves the structured filesystem `IOError` fields.

## Owning implementation

The VM and native checked bindings flush directly through their owning file
handle models. They do not call the legacy `_fs_flush_handle` builtin or infer
a structured error from its `false` sentinel. Native error construction occurs
after the filesystem handle mutex is released.

## Evidence

`tests/misc/testFsFlushResult.vj` covers a real temporary-file write, flush,
close, and readback. The invalid fixture covers both a non-handle and a closed
handle and requires the stable `fs/flush/invalidHandle` payload. The focused
checker runs both fixtures through source-backed VM and separately built native
executables.
