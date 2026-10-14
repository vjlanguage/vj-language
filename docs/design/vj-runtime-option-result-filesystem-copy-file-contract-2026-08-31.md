# VJ Runtime `Option`/`Result` Filesystem Copy-File Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice closes the filesystem file-copy migration under P3-01. It adds
`std.fs.copyFileResult(src, dst)` while leaving the legacy boolean API
unchanged for callers still being migrated.

## Public contract

`std.fs.copyFileResult(src: string, dst: string) -> Result<bool, object>`
returns `Result::Ok(true)` after the source bytes are copied and both streams
close successfully. Validation, source-open, destination-open, read, write,
and close failures return `Result::Err(error)` with the existing structured
filesystem `IOError` fields `domain`, `operation`, `path`, `code`, `message`,
and `nativeCode`.

A missing source is classified as `fs/copyFile/notFound`; a destination-open
failure reports the destination path in the structured error. Invalid VJ string
storage is classified as `fs/copyFile/invalidPath`.

## Owning implementation

The VM binding and native interop path both use dedicated checked implementations
that validate both paths and perform the copy directly. They do not call the
legacy boolean builtin or infer an error from `false`, so an existing source
and destination remain a successful `Ok(true)` result while an I/O failure is
an `Err(IOError)`.

## Evidence

`tests/misc/testFsCopyFileResult.vj` passed in both lanes:

- bytecode VM: a real temporary source was copied and read back byte-for-byte,
  then a missing source returned `fs/copyFile/notFound`;
- separately built native executable: the same success and failure checks
  passed.

Remaining P3-01 work includes rename and other package/database boundaries,
cancellation/fatal-error expansion, and the aggregate
success/absent/retryable/fatal/cancellation evidence gate.
