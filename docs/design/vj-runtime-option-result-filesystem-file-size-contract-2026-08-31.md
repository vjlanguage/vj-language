# VJ Runtime `Result` Filesystem File Size Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem file-size metadata boundary

## Contract

`std.fs.fileSizeResult(path)` is the public value-based file-size boundary:

```vj
fileSizeResult(path: string) -> Result<int, object>
```

- An accessible path returns `Result::Ok(size)` with the exact byte size.
- A failed metadata read returns `Result::Err(error)` where `error` is the
  existing structured `IOError` payload. Its stable fields include `domain`,
  `code`, `operation`, `path`, `message`, and `nativeCode`.
- A missing path therefore becomes `Err` with `domain == "fs"`,
  `operation == "fileSize"`, and `code == "notFound"`.
- The function owns no filesystem handle; the caller owns the returned
  `Result` value.

The new `_fs_file_size_checked` builtin is the direct VM/native checked
metadata path. It reports the platform `stat` failure through the existing
structured filesystem error contract; `fileSizeResult` catches that payload at
the public stdlib boundary and constructs the canonical `Result`. The legacy
`_fs_file_size` sentinel API remains available only for existing callers while
the migration proceeds; `fileSizeResult` does not wrap its `-1` result.

## Evidence

`tests/misc/testFsFileSizeResult.vj` covers exact size for a real temporary file
and a missing-path error. The fixture must print `FS_FILE_SIZE_RESULT_OK` under
both the bytecode VM and a separately emitted native executable. Last-modified
metadata, package, cancellation, and fatal-error migrations remain open under
P3-01.
