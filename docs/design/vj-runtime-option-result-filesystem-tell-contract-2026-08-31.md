# VJ Runtime `Option`/`Result` Filesystem Tell Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.tellResult(file)` to the canonical filesystem
Result boundary while keeping the legacy `Option<int>` `tell` API separate.

## Public contract

`std.fs.tellResult(file: any) -> Result<int, object>` returns
`Result::Ok(offset)` for a valid open file handle. Invalid, closed, or
wrong-kind handles return `Result::Err(error)` with `domain = "fs"`,
`operation = "tell"`, and `code = "invalidHandle"`. Underlying position
failures preserve the structured filesystem `IOError` fields.

## Owning implementation

The VM and native checked bindings query the offset directly through their
owning file handle models. They do not call the legacy `_fs_tell` builtin or
infer a structured error from its `-1` sentinel. Native errors are constructed
after releasing the filesystem handle mutex.

## Evidence

`tests/misc/testFsTellResult.vj` covers a real temporary-file write and exact
offset. The invalid fixture covers a non-handle and closed handle and requires
stable `fs/tell/invalidHandle` fields. The focused checker runs both fixtures
through source-backed VM and separately built native executables.
