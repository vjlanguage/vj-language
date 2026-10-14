# VJ Runtime `Option`/`Result` Filesystem Append Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.appendResult(path, content)` to the canonical
filesystem Result boundary while keeping the legacy boolean append API
separate for callers that have not migrated.

## Public contract

`std.fs.appendResult(path: string, content: string) -> Result<bool, object>`
returns `Result::Ok(true)` after the complete append and close succeed. Empty
content is valid and still requires a successful append open/close cycle.
Invalid paths, missing parents, open/write/close failures, and invalid native
string storage return `Result::Err(error)` with the existing structured
filesystem `IOError` fields.

## Owning implementation

The VM and native checked bindings open the path in append mode and perform the
write and close directly. They do not call the legacy `_fs_append_file`
boolean builtin or infer an error from `false`.

## Evidence

`tests/misc/testFsAppendResult.vj` covers an append with content and a valid
empty append, then verifies the exact file contents. The invalid fixture uses
a missing parent and requires `fs/append/notFound`. The focused checker runs
both fixtures through source-backed VM and separately built native executables.
