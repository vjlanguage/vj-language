# VJ Runtime `Option`/`Result` Filesystem Rename Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice closes the filesystem rename migration under P3-01. It adds
`std.fs.renameResult(oldPath, newPath)` while leaving the legacy boolean API
unchanged for callers still being migrated.

## Public contract

`std.fs.renameResult(oldPath: string, newPath: string) -> Result<bool, object>`
returns `Result::Ok(true)` when the platform rename succeeds. Validation and
rename failures return `Result::Err(error)` with the existing structured
filesystem `IOError` fields `domain`, `operation`, `path`, `code`, `message`,
and `nativeCode`. The failure path reports the requested destination path,
which is the path whose directory entry the operation must update.

A missing source is classified as `fs/rename/notFound`; invalid VJ string
storage is classified as `fs/rename/invalidPath`.

## Owning implementation

The VM binding and native interop path both use dedicated checked implementations
that validate both paths and call `rename` directly. They do not call the legacy
boolean builtin or infer an error from `false`; the VJ wrapper converts only the
structured exception into canonical `Result::Err`.

## Evidence

`tests/misc/testFsRenameResult.vj` passed in both lanes:

- bytecode VM: a real temporary source was renamed and read back from its
  target, then a missing source returned `fs/rename/notFound`;
- separately built native executable: the same success and failure checks
  passed.

Remaining P3-01 work includes package/database migration, cancellation/fatal
error expansion, and the aggregate success/absent/retryable/fatal/cancellation
evidence gate.
