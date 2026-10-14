# VJ Runtime `Result` Filesystem Temporary File Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, temporary-file creation boundary

## Contract

`std.fs.tempFileResult(prefix, suffix)` is the public value-based temporary
file creation boundary:

```vj
tempFileResult(prefix: string, suffix: string) -> Result<string, object>
```

- A successful creation returns `Result::Ok(path)` and the path names an
  existing caller-owned temporary file.
- A failed creation returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- An invalid path component becomes `Err` with `domain == "fs"`,
  `operation == "tempFile"`, and a non-empty existing error code. The exact
  code is delegated to the platform temporary-file backend; `tempFileResult`
  preserves that classification instead of inventing a new one.
- The caller owns the created temporary file and the returned `Result` value.

The native `_fs_temp_file_checked` builtin remains an internal implementation
boundary. `tempFileResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No empty-string
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsTempFileResult.vj` covers a real temporary-file creation and
an invalid-component error, with explicit cleanup. The fixture must print
`FS_TEMP_FILE_RESULT_OK` under both the bytecode VM and a separately emitted
native executable. Temporary-directory, metadata, package, cancellation, and
fatal-error migrations remain open under P3-01.
