# Introspection and Debugger Metadata

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Debugger data is derived from the canonical metadata graph and is available
only for `full` artifacts. Frames carry canonical `function_id` and
`artifact_identity`; locals and closure captures use validated descriptors.
Unavailable native aggregate or register-only values remain unavailable.

`std.reflect.frameCount`, `frameFunctionId`, `frameName`, `frameSourceFile`,
`frameLocalCount`, `frameLocalName`, `frameLocalValue`, and capture queries are
the program-facing read-only slice. The diagnostics/DAP layer may expose a
larger debugger view, but it must preserve the same canonical IDs.

Frame depth zero is the VJ caller of the reflection wrapper. Invalid depths,
indexes, stale IDs, and profile-erased data fail closed. Debugger metadata does
not grant private-member authority or source evaluation capability.
