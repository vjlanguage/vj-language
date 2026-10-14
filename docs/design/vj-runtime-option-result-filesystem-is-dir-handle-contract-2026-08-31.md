# VJ Runtime `Option`/`Result` Filesystem `isDirHandle` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

`std.fs.isDirHandleResult(value: any) -> Result<bool, object>` returns
`Ok(true)` for a directory handle, including a known closed directory handle,
and `Ok(false)` for a file handle. Non-handles return the structured
`fs/isDirHandle/invalidHandle` error. The VM and native checked bindings use
their owning handle representations directly and preserve handle kind after
close; native invalid-handle construction occurs after releasing the handle
mutex.

Evidence is provided by real temporary file/directory handles, closed-handle
cases, and non-handle fixtures in the focused VM/native checker.
