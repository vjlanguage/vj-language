# VJ Runtime `Result` Filesystem Directory Creation Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, recursive directory creation boundary

## Contract

`std.fs.mkdirAllResult(path)` is the public value-based recursive directory
creation boundary:

```vj
mkdirAllResult(path: string) -> Result<bool, object>
```

- A valid directory tree returns `Result::Ok(true)` after the tree exists.
- A failed creation returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- An empty path therefore becomes `Err` with `domain == "fs"`,
  `operation == "mkdirAll"`, and `code == "invalidPath"`.
- The function owns no directory handle; the caller owns the returned
  `Result` value.

The native `_fs_mkdir_all_checked` builtin remains an internal implementation
boundary. `mkdirAllResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No false
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsMkdirAllResult.vj` covers creation of a nested temporary
directory tree and an invalid-path error. The fixture must print
`FS_MKDIR_RESULT_OK` under both the bytecode VM and a separately emitted native
executable. Other filesystem metadata, package, cancellation, and fatal-error
migrations remain open under P3-01.
