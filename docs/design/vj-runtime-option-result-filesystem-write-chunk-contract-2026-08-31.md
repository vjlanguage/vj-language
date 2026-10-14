# VJ Runtime `Option`/`Result` Filesystem Write Chunk Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.writeChunkResult(file, content)` to the canonical
filesystem Result boundary while keeping the legacy integer `writeChunk` API
separate.

## Public contract

`std.fs.writeChunkResult(file: any, content: string) -> Result<int, object>`
returns `Result::Ok(bytesWritten)` for a valid open file handle. Empty content
is valid and returns `Result::Ok(0)`. Invalid, closed, or wrong-kind handles
return `Result::Err(error)` with `domain = "fs"`, `operation = "writeChunk"`,
and `code = "invalidHandle"`. Invalid arguments return `code =
"invalidArgument"`; write failures preserve the structured filesystem
`IOError` fields.

## Owning implementation

The VM and native checked bindings write directly through their owning file
handle models. They do not call the legacy `_fs_write_chunk` builtin or infer a
structured error from its `-1` sentinel.

## Evidence

`tests/misc/testFsWriteChunkResult.vj` covers a real temporary-file payload and
empty write, then verifies the exact bytes. The invalid fixture covers a
non-handle value and requires the stable `fs/writeChunk/invalidHandle` payload.
The focused checker runs both fixtures through source-backed VM and separately
built native executables.
