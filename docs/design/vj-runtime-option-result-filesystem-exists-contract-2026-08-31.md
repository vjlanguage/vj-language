# VJ Runtime `Option`/`Result` Filesystem Exists Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.existsResult(path)` to the canonical filesystem
Result boundary while keeping the legacy boolean API separate for callers that
have not migrated.

## Public contract

`std.fs.existsResult(path: string) -> Result<bool, object>` returns
`Result::Ok(true)` when `stat` finds the path and `Result::Ok(false)` only for
`ENOENT`, meaning the path is absent. Invalid paths and other platform errors
return `Result::Err(error)` with the existing structured filesystem `IOError`
fields `domain`, `code`, `operation`, `path`, `message`, and `nativeCode`.

An empty path is invalid and is classified as `fs/exists/invalidPath`.
Permission, path-component, and other `stat` failures are not converted into
an absent value.

## Owning implementation

The VM and native checked bindings call `stat` directly. They do not call the
legacy `_fs_exists` sentinel builtin or infer an error from `false`; only the
specific `ENOENT` result becomes `Result::Ok(false)`.

## Evidence

`tests/misc/testFsExistsResult.vj` covers a real temporary file and its
post-delete absent state. `tests/misc/testFsExistsResultInvalid.vj` covers the
invalid empty-path error. The focused checker runs both fixtures through the
source-backed bytecode VM and separately built native executables.
