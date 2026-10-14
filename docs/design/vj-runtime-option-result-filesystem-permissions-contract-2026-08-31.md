# VJ Runtime `Result` Filesystem Permissions Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem permission-read boundary

## Contract

`std.fs.permissionsResult(path)` is the public value-based permission-read
boundary:

```vj
permissionsResult(path: string) -> Result<int, object>
```

- An accessible path returns `Result::Ok(mode)` with the portable permission
  bits.
- A failed permission read returns `Result::Err(error)` where `error` is the
  existing structured `IOError` payload. Its stable fields include `domain`,
  `code`, `operation`, `path`, `message`, and `nativeCode`.
- A missing path therefore becomes `Err` with `domain == "fs"`,
  `operation == "permissions"`, and `code == "notFound"`.
- The function owns no filesystem handle; the caller owns the returned
  `Result` value.

The native `_fs_permissions_checked` builtin remains an internal
implementation boundary. `permissionsResult` catches its already-structured
error at the public stdlib boundary and constructs the canonical `Result`
variant. No negative sentinel, compatibility alias, or second error
representation is introduced.

## Evidence

`tests/misc/testFsPermissionsResult.vj` covers permission reading on a real
temporary file and a missing path. The fixture must print
`FS_PERMISSIONS_RESULT_OK` under both the bytecode VM and a separately emitted
native executable. Remaining filesystem metadata, package, cancellation, and
fatal-error migrations remain open under P3-01.
