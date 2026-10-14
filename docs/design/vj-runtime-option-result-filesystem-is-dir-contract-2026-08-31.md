# VJ Runtime `Option`/`Result` Filesystem Is-Directory Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice closes the filesystem directory classification migration under
P3-01. It adds `std.fs.isDirResult(path)` while leaving the legacy boolean API
unchanged for callers still being migrated.

## Public contract

`std.fs.isDirResult(path: string) -> Result<bool, object>` returns:

- `Result::Ok(true)` when `stat` identifies a directory;
- `Result::Ok(false)` when `stat` succeeds and the path is not a directory,
  including a regular file;
- `Result::Err(error)` when path validation or `stat` fails, with the existing
  structured filesystem `IOError` fields `domain`, `operation`, `path`, `code`,
  `message`, and `nativeCode`.

A missing path is classified as `fs/isDir/notFound`; invalid VJ string storage
is classified as `fs/isDir/invalidPath`.

## Owning implementation

The VM binding and native interop path both use dedicated checked implementations
that call `stat` directly. They do not call the legacy boolean builtin and do
not infer an error from `false`; this preserves the distinction between a
non-directory result and a filesystem failure. The VJ wrapper converts only the
structured exception into canonical `Result::Err`.

## Evidence

`tests/misc/testFsIsDirResult.vj` passed in both lanes:

- bytecode VM: a real temporary directory returned `Ok(true)`, a real
  temporary file returned `Ok(false)`, and a missing path returned
  `fs/isDir/notFound`;
- separately built native executable: the same positive and negative checks
  passed.

Remaining P3-01 work includes copy/rename boolean boundaries, database and
package migration, cancellation/fatal-error expansion, and the aggregate
success/absent/retryable/fatal/cancellation evidence gate.
