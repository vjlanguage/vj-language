# WF6-M08 LSP Navigation and Source-Range Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

The canonical `tests/lsp/corpus/workflowControls.vj` fixture was exercised
through the native `vjls --stdio` protocol. The focused navigation result was:

| Request | Result |
| --- | --- |
| document symbols | 3 |
| Activity definition | 1 target, declaration range `line 0, characters 9..16` |
| references | exactly 2, including declaration and workflow use |
| folding ranges | 4, all ordered and source-valid |

All requests returned without JSON-RPC errors and the session completed its
shutdown handshake. This closes the focused workflow definition/reference/
symbol/source-range ownership boundary; broader navigation and incremental
edit behavior remain separate WF6 cells.
