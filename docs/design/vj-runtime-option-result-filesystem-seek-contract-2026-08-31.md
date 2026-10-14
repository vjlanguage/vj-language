# VJ Runtime `Option`/`Result` Filesystem Seek Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.seekResult(file, offset, origin)` to the canonical
filesystem Result boundary while keeping the legacy boolean `seek` API
separate.

## Public contract

`std.fs.seekResult(file: any, offset: int, origin: string) -> Result<bool, object>`
returns `Result::Ok(true)` after a valid open file handle is positioned from
`set`, `cur`, or `end`. Invalid, closed, or wrong-kind handles return
`Result::Err(error)` with `domain = "fs"`, `operation = "seek"`, and
`code = "invalidHandle"`. Invalid arguments, including an unsupported origin,
return `code = "invalidArgument"`; underlying seek failures preserve the
structured filesystem `IOError` fields.

## Owning implementation

The VM and native checked bindings parse the origin and seek directly through
their owning file handle models. They do not call the legacy `_fs_seek` builtin
or infer a structured error from its `false` sentinel. Native error construction
occurs after the filesystem handle mutex is released.

## Evidence

`tests/misc/testFsSeekResult.vj` covers a real temporary-file write, reposition,
and readback. The invalid fixture covers a non-handle and unsupported origin
and requires stable `fs/seek` error fields. The focused checker runs both
fixtures through source-backed VM and separately built native executables.
