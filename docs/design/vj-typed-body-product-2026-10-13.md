# VJ Typed Body Product

## Decision

The semantic checker and the execution lowerer must share one immutable body
product. The execution path must not call `CheckedExpressionCfg::statement`
or `CheckedExpressionCfg::expression` on source AST nodes after semantic
validation has completed.

`CheckedTypedBody` is currently only a fact index. It is not sufficient for
execution because it does not encode operand edges, storage operations,
control-flow edges, call arguments, closure captures, literals, or source
locations. Treating it as a cache and retaining AST pointers would preserve the
current ownership error.

The first migration slice now seals semantic expression order and direct
operand topology. These records still retain source pointers as provenance;
they are deliberately not treated as the final runtime representation.

## Target contract

Each checked function owns an immutable `TypedBodyGraph` containing:

- stable node IDs and source locations;
- typed expression and storage operations;
- explicit operand and projection edges;
- declaration and local-slot bindings;
- direct, indirect, host-call, and closure edges;
- closure capture descriptors and shared-cell requirements;
- basic blocks, terminators, and incoming value transfers;
- literal and type identities owned by the source generation.

The graph is published once by the semantic generation. Runtime components may
relocate authenticated table indices into their package address space, but may
not reconstruct nodes from AST pointers.

## Invariants

1. Every graph node belongs to exactly one checked function generation.
2. Every type, function, literal, and capture identity is canonical for that
   generation before publication.
3. A graph is immutable after publication; concurrent runtimes only borrow it.
4. A closure descriptor contains callable signature and capture layout without
   requiring the target executable frame.
5. A target frame and operation plan are materialized only when invocation
   crosses the execution boundary.
6. Failed graph construction publishes no partial body, literal, capture, or
   root-table state.
7. Artifact serialization and source execution consume the same graph format.

## Migration order

1. Extend semantic publication with compact expression and statement node IDs,
   operand edges, and operation metadata while retaining AST provenance for
   diagnostics only.
2. Add a graph-to-`CheckedFunctionTables` lowerer and compare its output with
   the existing AST lowerer on every supported function shape.
3. Switch source and artifact body publication to the graph lowerer behind one
   owning boundary.
4. Delete the AST lowerer from the ordinary runtime path after correctness and
   representative workload gates pass.
5. Keep the AST lowerer only as an explicit migration diagnostic until the
   graph path has independent evidence, then remove it.

## Rejected approaches

- A runtime memoization layer around AST lowering: this still makes the runtime
  depend on source AST ownership and does not remove the duplicate traversal.
- Eagerly materializing every function: this increases source-cold startup and
  violates lazy function-object creation.
- Capturing the current lowering context in a background job: its function,
  lambda, type, literal, and capture maps are generation-local and would leave
  dangling or mixed address spaces.

## Acceptance

The change is accepted only when graph and legacy lowerers produce equivalent
validated responses and package effects, all retained component tests pass, and
an ordinary source-cold trace shows no runtime AST body traversal. Startup
measurements must be repeated on the fixed VJ/Node workload after the complete
product correctness gate; this design document is not a performance result.
