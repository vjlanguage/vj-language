# WF6-M09 Incremental Workflow Recovery Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

One native `vjls --stdio` session opened the canonical workflow document and
applied two full-text incremental updates:

```text
valid source -> incomplete parallel block -> restored valid source
diagnostics: 0 -> 1 -> 0
```

After the final update, `textDocument/documentSymbol` returned all 3 symbols.
The server emitted no stderr, completed the shutdown handshake, and did not
need a restart between edits. This closes the focused incremental diagnostic
recovery boundary; broader edit-operation coverage remains outside this cell.
