# VJ Runtime `Result` Filesystem Delete Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem delete boundary

## Contract

`std.fs.deleteResult(path)` is the public value-based delete boundary:

```vj
deleteResult(path: string) -> Result<bool, object>
```

- A deleted file or directory returns `Result::Ok(true)`.
- A failed delete returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- A second delete of the removed path therefore becomes `Err` with
  `domain == "fs"`, `operation == "delete"`, and `code == "notFound"`.
- The function owns no filesystem handle; the caller owns the returned
  `Result` value.

The native `_fs_delete_checked` builtin remains an internal implementation
boundary. `deleteResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No false
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsDeleteResult.vj` covers deletion of a real temporary file,
post-delete absence, and the missing-path error. The fixture must print
`FS_DELETE_RESULT_OK` under both the bytecode VM and a separately emitted native
executable. Remaining filesystem metadata, package, cancellation, and fatal
error migrations remain open under P3-01.
