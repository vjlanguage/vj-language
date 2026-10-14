# VJ Runtime filesystem chunk `Option` boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 filesystem chunk slice

## Policy

`std.fs.readChunk(file, maxBytes)` returns the canonical `Option<string>`
type. `Option::Some(bytes)` means the open file produced one non-empty chunk.
`Option::None` means no bytes were produced because the file is at EOF, the
handle is invalid or closed, the value is not a file handle, or the request is
invalid.

The public module performs this conversion at the existing file-handle
boundary. The private `_fs_read_chunk` builtin remains an internal raw
transport and is not exposed as a second public API. No empty-string alias or
compatibility wrapper is added.

## Ownership

`readChunk` borrows the file handle and never closes or transfers it. The
caller retains explicit ownership through `std.fs.close`; `Option::None` never
releases or replaces the resource.

This slice intentionally does not classify EOF, invalid-handle, and argument
errors separately. A later filesystem `Result` slice must add that distinction
at the owning filesystem implementation rather than infer it from `None`.

## Evidence

`tests/misc/testStdFsHandles.vj` covers `Some("alpha")`, `Some("beta")`,
`None` at EOF, and `None` after explicit close. The fixture passes in the VM
and as a separately built native executable, and the stdlib handle checker
passes both lanes.

This closes only the file-chunk `Option` conversion slice. Other filesystem
content/stat/operation boundaries, error classification, and the aggregate
P3-01 evidence gate remain open.
