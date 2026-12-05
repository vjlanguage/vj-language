# Workflow IR ownership

<!-- VJ-DOC-SCOPE: current ABI owner map; Workflow runtime is excluded from the ordinary product build -->

The public Workflow IR shape and ABI version are defined in [`include/vj/workflow.hpp`](../../include/vj/workflow.hpp). Structural validation and storage are implemented in [`src/workflow/ir/workflow_ir.cpp`](../../src/workflow/ir/workflow_ir.cpp). The header declares operation kinds, child-block roles, argument descriptors, source locations, and validation errors; the validator is the authority for accepted shapes and reachability.

The compiler and runtime are separate Workflow subsystem owners. Their presence does not qualify Workflow behavior in the ordinary product: the root product build excludes Workflow lowering and scheduler/runtime. See the [current architecture map](vj-current-architecture-2026-11-09.md) for product routing and the [Workflow grammar record](vj-workflow-language-grammar-specification-2026-08-07.md) for the historical syntax reference. Verify any behavior claim against current owners and an invoked fixture.
