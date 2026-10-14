# Workflow IR Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

This document records the initial graph-only Workflow IR prototype. It was
removed before public workflow release because it could not represent a
structured execution contract. The canonical replacement is documented in
`docs/design/workflow-structured-ir.md`.

## Ownership

- The VJ parser and semantic analyzer own source parsing, name resolution,
  type checking, and diagnostics for workflow-capable VJ source.
- The workflow compiler owns lowering a semantically valid source construct to
  `VjWorkflowIr`.
- The Workflow Platform runtime owns execution of validated Workflow IR. It
  must not parse VJ source and must not infer missing source semantics.
- Canvas and external clients exchange a separately versioned workflow
  definition/layout contract. They do not use React Flow state as IR.

## ABI

The graph-only ABI and local graph runtime are intentionally deleted. They have
no compatibility guarantee and must not be reintroduced.

Version 1 records source ranges on nodes and edges. Lowering must preserve the
origin location of each generated IR item so later diagnostics can refer back
to VJ source without coupling the runtime to the parser AST.

## Version 1 structural invariants

- Node IDs are nonzero and unique within a workflow.
- Node kinds are closed to the public version-1 enum.
- A workflow has at least one node and one explicitly selected entry node.
- The selected entry node exists.
- Every edge endpoint refers to a known node.
- Structural validation is deterministic and returns the failing node or edge
  index without executing workflow code.

Execution semantics, persistence, retries, scheduling, connectors, and
distributed ownership remain separate follow-up work.


## Lowering rule

The semantic layer may call Workflow IR construction only after the source
construct has passed ordinary VJ semantic checks. A lowering failure must be a
compiler diagnostic attached to the recorded source location. The runtime may
assume structural validation succeeded, but it must still reject an unsupported
IR ABI.
