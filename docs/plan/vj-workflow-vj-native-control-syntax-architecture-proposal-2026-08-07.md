# VJ-native Workflow control proposal (2026-08-07)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical proposal. Its G-level status, backlog, and
> execution recipes are not current runtime acceptance or build instructions.

This proposal described native VJ syntax for Workflow controls. Its grammar and
syntax boundary are summarized in the
[Workflow language grammar specification](../design/vj-workflow-language-grammar-specification-2026-08-07.md).
The broader capability inventory remains in the
[control grammar matrix](vj-workflow-control-grammar-matrix-2026-08-07.md).

## Current source boundary

The current compiler retains Workflow AST definitions in
`src/parser/ast_workflow.cpp`, Workflow IR in `src/workflow/ir/workflow_ir.cpp`,
and compiler support in `src/workflow/compiler/`. `build/compiler_core.zig`
registers the AST and IR sources; the language-server tool also includes the
Workflow compiler and IR. The ordinary product build excludes the Workflow
scheduler/runtime, as documented by the grammar specification and
`build/runtime.zig`.

`build/tests/workflow.zig` defines source-backed Workflow test steps, but this
review found no caller registering that module in the root build graph. Its
presence does not establish maintained test execution or runtime acceptance.
The grammar inventory checker records ownership relationships; it does not
prove that every grammar production matches parser behavior or that runtime
controls are accepted.

Use the compiler sources and registered product gates for current behavior.
This proposal remains only as a dated rationale and navigation record.
