# WF6-M06 Formatter Recovery and Source-Range Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

Three direct native-vjls recovery snapshots were exercised through the real
stdio protocol:

| Snapshot | Diagnostic | Formatting | Symbols |
| --- | --- | --- | --- |
| incomplete indented workflow block | 1 stable `vjls/llstar` range | non-error response | non-error response |
| malformed indentation | 1 stable `vjls/llstar` range | non-error response | non-error response |
| incomplete brace block | 1 stable `vjls/llstar` range | non-error response | non-error response |

All three sessions completed the shutdown/exit handshake. Every diagnostic
range was ordered and within the recovery source; every formatting edit range
was valid. The server did not crash, truncate its protocol stream, or return an
invalid response while recovering the workflow block.

This closes the focused indentation/brace recovery boundary for WF6-M06. It
does not claim complete incremental-edit coverage; that remains WF6-M09.
