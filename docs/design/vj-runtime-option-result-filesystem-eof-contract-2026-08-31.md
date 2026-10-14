# VJ Runtime `Option`/`Result` Filesystem EOF Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

`std.fs.eofResult(file: any) -> Result<bool, object>` returns `Ok(true)` or
`Ok(false)` for a valid open file handle according to the stream EOF flag.
Invalid, closed, and wrong-kind handles return structured
`fs/eof/invalidHandle` errors. The VM and native checked bindings query their
owning file handles directly and do not infer errors from the legacy boolean
`eof` sentinel; native errors are raised after releasing the handle mutex.

Evidence is provided by the real temporary-file EOF and invalid-handle
fixtures in the focused VM/native checker.
