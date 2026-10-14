# VJ Runtime `Option`/`Result` Filesystem Last-Modified Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice closes the filesystem metadata migration for modification time under
P3-01. It adds `std.fs.lastModifiedResult(path)` without changing the legacy
sentinel API used by existing callers.

## Public contract

`std.fs.lastModifiedResult(path: string) -> Result<int, object>` returns:

- `Result::Ok(timestamp)` when `stat` succeeds, where `timestamp` is the Unix
  modification time in seconds;
- `Result::Err(error)` when validation or `stat` fails, where `error` is the
  existing structured filesystem `IOError` object with stable `domain`,
  `operation`, `path`, `code`, `message`, and `nativeCode` fields.

A missing path is classified as `fs/lastModified/notFound`. Invalid VJ string
storage is classified as `fs/lastModified/invalidPath`.

## Owning implementation

The VM binding and native interop path both call dedicated checked
implementations. They do not call the legacy `_fs_last_modified` sentinel and
do not translate `-1` into an error after the fact. The public VJ wrapper only
converts the structured exception into canonical `Result::Err`.

The legacy `std.fs.lastModified` and `_fs_last_modified` remain unchanged for
callers still being migrated; no compatibility alias or fallback was added.

## Evidence

`tests/misc/testFsLastModifiedResult.vj` passed in both lanes:

- bytecode VM: a real temporary file returned a positive timestamp and a
  missing path returned `fs/lastModified/notFound`;
- separately built native executable: the same success and failure assertions
  passed.

Remaining P3-01 work includes other boolean/sentinel filesystem boundaries,
database and package migration, cancellation/fatal-error expansion, and the
aggregate success/absent/retryable/fatal/cancellation evidence gate.
