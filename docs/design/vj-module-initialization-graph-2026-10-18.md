# Checked module initialization graph

Status: pending checked-provider integration decision. The Rust source planner already enforces dependency-first initialization and cycle rejection. The checked-provider graph contract below remains unimplemented and is not product acceptance.

## Evidence boundary

The original diagnostic acquisition cited by the previous version is absent from this checkout. Later dated final-goal audits describe scoped core/transport acquisitions and report that ordinary source/provider composition and graph artifact transport remain incomplete. Those records also identify their raw acquisition payloads as unavailable. This file therefore preserves the design boundary without treating the old output table as locally verified evidence.

The diagnosis separates the checked graph problem into semantic import edges, exact provider module witnesses, initializer ownership, reachable launch roots, and transport through storage/artifact publication. Recheck each owning boundary in current source before implementation.

## Compared designs

ECMAScript evaluates requested modules through module records and dependency
traversal; see the official [module specification](https://tc39.es/ecma262/2026/multipage/ecmascript-language-scripts-and-modules.html).
Go initializes dependencies first and specifies its own package ordering; see
[program initialization](https://go.dev/ref/spec#Program_initialization).
These illustrate two distinct contracts, not interchangeable implementations.

The source planner currently traverses source imports in declaration order and rejects cycles (`engine/src/module_initialization.rs`; `engine/src/module_graph.rs` tests). Preserve that behavior across source and checked representation: depth-first, dependency-first postorder, with outgoing edges in source declaration order.
Do not import ECMAScript's cyclic or asynchronous module semantics, or Go's
package sorting rule, implicitly. A future semantic change requires its own
decision and equivalence evidence.

The following alternatives are rejected:

| Alternative | Reason |
|---|---|
| Move the whole provider list to the first external import | Still executes factory-only modules and loses interleaving between public subpaths |
| Merge provider lists as ordering constraints | Factory sibling ordering is not an application dependency; it can create false cycles |
| Reparse provider sources for scheduling | Restored artifacts must have sufficient checked authority without hydrated source owners |
| Infer initializer owner from package or function ranges | One package has multiple modules; ownership requires exact checked witnesses |

## Contract and representation

Publish one immutable initialization graph with the checked program. Every module
record contains its full `CheckedModuleOwner`, ordered outgoing target witnesses,
and ordered initializer `CheckedFunctionId` values. Keep a record for modules
with no executable body: a re-export or side-effect-only dependency still changes
reachability and order. Record the launch root independently from storage units
and public export roots; a provider factory is not a consumer launch root.

One private admission transaction constructs graph rows from the checked static
import/re-export graph. External rows come from the exact paired checked provider
and must agree with semantic admission's module context. A provider export maps
to its actual public module root, including re-export routing; a function's body
owner alone is insufficient to select that root. Transitive outgoing witnesses
must agree across all participating source and provider catalogs.

Canonical serialization sorts records by physical identity but retains edge
order and within-module initializer order. Source unit identity and complete
artifact authentication bind the rows, including empty module rows. Distinct
concrete generic units may refer to the same immutable module record; they must
not create a second module initializer. Retaining a complete owner must retain
the identical graph, and root metadata must equal the admitted catalog union.

Do not implement a permissive optional graph for ordinary product artifacts.
Anonymous embedding, if retained, needs an explicit separately validated contract;
it must not become a fallback for missing ordinary module authority.

## Integration requirements

The immutable module graph must retain exact package/generation witnesses,
ordered edges and per-module initializer ownership, including body-free modules.
Admission validates the full catalog and rejects conflicting owners, dangling
edges, duplicate initializer ownership, cycles and malformed bounds before any
effects. One iterative DFS derives the dependency-first schedule for the exact
launch root; all source, restore and runtime tiers consume that order. Shared
modules initialize once and unreachable provider factory modules produce no
effects. Publication, optimization, capture and restore retain the same graph
binding. Allocation failure publishes no partial runnable program, and failed
initialization does not retry through another schedule.

Carry the graph through unit/root publication and artifact codecs. Retire obsolete
formats rather than adding a fallback selector. Acceptance needs source/program/
AOT differential tests for sibling order, public subpaths, shared diamonds,
body-free and side-effect modules, factory-only modules, malformed ownership and
ordering, mutation, and allocation rollback. The broader replacement gate also
requires portable template authority and the composition/invalidation matrix.
