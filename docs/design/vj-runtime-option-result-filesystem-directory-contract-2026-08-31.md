# VJ Runtime filesystem directory `Option` boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 filesystem directory slice

## Policy

`std.fs.readDirNext(dir)` returns the canonical `Option<string>` type.
`Option::Some(name)` means one directory entry was read. `Option::None` means
the directory has reached end-of-enumeration or the handle is invalid, closed,
the value is not a directory handle, or the platform cannot enumerate it.

The public module performs this conversion at the existing directory-handle
boundary. The private `_fs_read_dir_next` builtin remains an internal raw
transport and is not exposed as a second public API. No empty-string alias or
compatibility wrapper is added.

This slice intentionally does not classify end-of-directory, invalid handle,
and platform errors separately. A later filesystem `Result` slice must add
that distinction at the owning filesystem implementation rather than infer it
from `Option::None`.

## Ownership

`readDirNext` does not transfer or close the directory handle. The caller keeps
explicit ownership and must use `std.fs.close`; returning `Option::None` never
reopens, replaces, or releases a directory resource.

## Evidence

`tests/misc/testStdFsHandles.vj` covers a successful `Some(name)` enumeration
and `None` after explicit close, including VM and native execution through the
stdlib handle checker and native pipeline.

This closes only the directory-enumeration `Option` conversion slice. File
contents, file handles, filesystem error classification, and the aggregate
P3-01 evidence gate remain open.
