# VJ Runtime `Option`/`Result` Filesystem `isOpen` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

`std.fs.isOpenResult(handle: any) -> Result<bool, object>` returns
`Ok(true)` for an open file or directory handle and `Ok(false)` for a handle
that remains known but has been explicitly closed. Non-handles return the
structured `fs/isOpen/invalidHandle` error. The VM and native checked bindings
query their owning handle models directly; the native implementation preserves
the closed record as a valid false state and raises invalid-handle errors only
after releasing the handle mutex.

Evidence is provided by real temporary file/directory handles and non-handle
fixtures in the focused VM/native checker.
