# Introspection and Debugger Metadata

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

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
