# Interactive submissions proposal

<!-- VJ-DOC-SCOPE: proposed; not implemented; reviewed 2026-12-06 -->

The proposal is to add persistent source submissions to the checked C++
execution owner without creating a second runtime. No interactive frontend,
REPL, or debugger owner was found in the current product build. The former
claim that `CheckedSourceSession` provides this boundary is unsupported by the
current source tree.

Retained design choices:

- Check a complete candidate submission before publication or user effects.
- Publish declarations and executable state atomically; run an accepted entry
  once. Runtime failure keeps prior effects and accepted declarations.
- Keep source/compiler storage alive while accepted code can reference it.
- Serialize admission, execution, cancellation, and close on one owner; close
  tasks and resources before releasing code and source storage.
- Preserve source spans; never replay prior top-level effects as a wrapper.

The C++ product owners are mapped in
[`the current architecture record`](vj-current-architecture-2026-11-09.md).
The proposal's former cross-language analogies, detailed migration sequence,
debugger transport requirements, and acceptance checklist are not current
implementation guidance. Product value, scope, and frontend binding policy
remain unresolved design judgments; no performance benefit is established.
