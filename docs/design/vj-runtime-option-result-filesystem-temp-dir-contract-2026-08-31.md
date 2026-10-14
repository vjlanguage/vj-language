# VJ Runtime `Result` Filesystem Temporary Directory Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, temporary-directory creation boundary

## Contract

`std.fs.tempDirResult(prefix)` is the public value-based temporary directory
creation boundary:

```vj
tempDirResult(prefix: string) -> Result<string, object>
```

- A successful creation returns `Result::Ok(path)` and the path names an
  existing caller-owned temporary directory.
- A failed creation returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- An invalid path component becomes `Err` with stable `domain == "fs"` and
  `operation == "tempDir"`; the exact non-empty error code remains delegated
  to the platform temporary-directory backend.
- The caller owns the created temporary directory and the returned `Result`
  value.

The native `_fs_temp_dir_checked` builtin remains an internal implementation
boundary. `tempDirResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No empty-string
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsTempDirResult.vj` covers real temporary-directory creation
and an invalid-component error, with explicit cleanup. The fixture must print
`FS_TEMP_DIR_RESULT_OK` under both the bytecode VM and a separately emitted
native executable. Remaining filesystem metadata, package, cancellation, and
fatal-error migrations remain open under P3-01.
