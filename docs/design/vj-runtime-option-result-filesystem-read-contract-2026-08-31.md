# VJ Runtime `Result` Filesystem Read Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31
Scope: P3-01 `Option` and `Result`, filesystem read boundary

## Contract

`std.fs.readResult(path)` is the public value-based read boundary:

```vj
readResult(path: string) -> Result<string, object>
```

- A readable file returns `Result::Ok(contents)`.
- A failed read returns `Result::Err(error)` where `error` is the existing
  structured `IOError` payload. Its stable fields include `domain`, `code`,
  `operation`, `path`, `message`, and `nativeCode`.
- A missing path therefore becomes `Err` with `domain == "fs"`,
  `operation == "read"`, and `code == "notFound"`.
- The function owns no filesystem handle; it returns the read value and the
  caller owns the returned `Result` value.

The native `_fs_read_checked` builtin remains an internal implementation
boundary. `readResult` catches its already-structured error at the public
stdlib boundary and constructs the canonical `Result` variant. No empty-string
sentinel, compatibility alias, or second error representation is introduced.

## Evidence

`tests/misc/testFsReadResult.vj` covers both a successful temporary-file read
and a missing-file `notFound` error. The fixture must print
`FS_READ_RESULT_OK` under both the bytecode VM and a separately emitted native
executable. The broader P3-01 filesystem migration remains open for write,
directory, metadata, cancellation, and fatal-error boundaries.
