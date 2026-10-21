# Declaration-owned initializer construction

Decision before implementation. This removes pooled initializer construction from
the executable discovery owner. Complete package lowering, independent package IDs
and canonical concrete-instance units remain required work; no blocker closes here.

## Attribution and compared designs

The declaration-plan checkpoint matches five common declaration keys across two
independent providers but still fails shared source construction after19 supports.
CheckedExecutionInstances currently combines every global's checked roots, lambda
inventory and callable references into one global discovery/type view. A second
lambda-to-declaration map reconstructs origin after that aggregation. This blocks
selecting exact package-owned initializer resources before lowering.

[Rust statics](https://doc.rust-lang.org/reference/items/static-items.html#statics--generics)
retain one declared static across generic instances. [LLVM globals](https://llvm.org/docs/LangRef.html#global-variables)
separate a definition from references. VJ retains the existing declaration-owned
runtime allocation policy and applies declaration ownership to compiler discovery.
It does not adopt Rust constant-initializer, cleanup or concurrency semantics.

Rejected: serialize the pooled graph into every package, slice already lowered
functions away from their data, retain the old pooled discovery as an adapter, or
infer lambda origin from names. One initializer construction record per exact
checked global replaces the pooled discovery and reverse ownership map.

## Invariants and lifetimes

Each record owns its checked discovery and callable/type view, pins the exact
canonical variable definition and retains input dependency order. Generic function
instances remain coordinated by the existing shared checked instance collector;
per-declaration callable views do not create duplicate runtime storage or an
evaluator. Duplicate canonical globals and cross-declaration lambda AST ownership
reject before publication. Source checking still validates the full static graph.

Ordinary initializer CFG lowering must use the same declaration's view as discovery.
Each deferred global lambda directly retains its initializer record index and view;
its provenance comes from that record, not another application-wide reverse map.
Heap-owned records remain address-stable while the vector grows. The immutable
lowering context pins the instance collector and semantic generation for all jobs.
Failed collection/lowering publishes no partial source program. Existing allocation
failure retry, publication locks, cancellation, GC roots, tier fallback and shutdown
contracts remain unchanged. Compiler collection is exclusive; published reads use
the existing source publication protocol. No wire layout changes are needed.

The existing graph supplies initialization execution order. Canonical declaration
inventory is not a replacement order. Per-global discovery is not yet independent
package/type/resource construction: the ordinary lowerer still assembles an
application-wide table, which remains an explicit migration gap.

## Acceptance and migration

Remove pooled discovery/type state and its reverse lambda owner map; consume the
new records in type-root capture, lambda declaration/provenance and initializer CFG
lowering on ordinary product paths. Verify multiple global closures with different
generic arguments, lambda provenance/views, exact initialization order and once-only
state, delayed publication after stack/source handles are released, artifact/AOT
results and source-free replay. Cover canonical duplicate rejection and allocation
failure cleanup with explicitly scoped evidence. Run Fast/Safe core and ordinary
package/application/cancellation/promotion/invalidation checks on the exact producer.
Retain the original source diamond failure until complete package construction passes.

Backend/automation benefit is precise initializer and shared-data ownership. Agent
benefit is direct provenance and fewer aggregate reconstruction rules. Placement is
compiler executable discovery/lowering. Cost is one owned record/view per global;
removed pooled maps are not retained as compatibility state. Startup/memory effect
and expected improvement remain unknown; no new Node comparison is authorized.
