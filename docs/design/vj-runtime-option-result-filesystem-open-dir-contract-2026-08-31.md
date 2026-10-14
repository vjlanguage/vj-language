# VJ Runtime `Option`/`Result` Filesystem Directory Open Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates `std.fs.openDirResult(path)` to the canonical filesystem
Result boundary while keeping the legacy nullable `openDir` API separate.

## Public contract

`std.fs.openDirResult(path: string) -> Result<any, object>` returns
`Result::Ok(handle)` after the directory handle is opened. The handle remains
caller-owned and must be closed with `std.fs.close`. Empty or overlong paths
return `Result::Err` with `code = "invalidPath"`; missing directories and
other open failures preserve the structured filesystem `IOError` as
`Result::Err(error)`.

## Owning implementation

The VM checked binding uses the directory owner with an explicit native-error
out parameter, preserving `std::filesystem::error_code` before wrapping the
handle. The native checked binding opens and registers the directory handle
directly. Neither path calls the legacy `_fs_open_dir` builtin or infers an
error from a null/zero sentinel.

## Evidence

`tests/misc/testFsOpenDirResult.vj` covers a real temporary directory,
directory-handle classification, and explicit close. The negative fixture
covers a missing directory and an empty path with stable error fields. The
focused checker runs both fixtures through source-backed VM and separately
built native executables.
