# VJ Runtime `Result` Filesystem Permission Update Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem permission-write boundary

## Contract

`std.fs.setPermissionsResult(path, mode)` is the public value-based permission
update boundary:

```vj
setPermissionsResult(path: string, mode: int) -> Result<bool, object>
```

- A successful update returns `Result::Ok(true)`.
- A failed update returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- A missing path therefore becomes `Err` with `domain == "fs"`,
  `operation == "setPermissions"`, and `code == "notFound"`.
- The function owns no filesystem handle; the caller owns the returned
  `Result` value.

The native `_fs_set_permissions_checked` builtin remains an internal
implementation boundary. `setPermissionsResult` catches its already-structured
error at the public stdlib boundary and constructs the canonical `Result`
variant. No false sentinel, compatibility alias, or second error representation
is introduced.

## Evidence

`tests/misc/testFsSetPermissionsResult.vj` covers a real temporary-file
permission update and a missing-path error. The fixture must print
`FS_SET_PERMISSIONS_RESULT_OK` under both the bytecode VM and a separately
emitted native executable. Remaining filesystem metadata, package,
cancellation, and fatal-error migrations remain open under P3-01.
