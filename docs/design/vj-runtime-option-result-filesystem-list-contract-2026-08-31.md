# VJ Runtime `Result` Filesystem Directory Listing Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem directory listing boundary

## Contract

`std.fs.listDirResult(path)` is the public value-based directory listing
boundary:

```vj
listDirResult(path: string) -> Result<[string], object>
```

- An accessible directory returns `Result::Ok(entries)` with the complete
  immediate-entry name array.
- A failed listing returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- A missing directory therefore becomes `Err` with `domain == "fs"`,
  `operation == "listDir"`, and `code == "notFound"`.
- The function owns no directory handle; the caller owns the returned `Result`
  and entry array.

The native `_fs_list_dir_checked` builtin remains an internal implementation
boundary. `listDirResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No empty-array
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsListDirResult.vj` covers a real temporary directory with two
entries and a missing-directory error. The fixture must print
`FS_LIST_RESULT_OK` under both the bytecode VM and a separately emitted native
executable. Filesystem metadata, package, cancellation, and fatal-error
migrations remain open under P3-01.
