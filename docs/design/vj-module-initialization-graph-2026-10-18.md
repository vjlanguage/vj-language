# Checked module initialization graph

Status: implementation decision; not implemented or accepted. The ordinary
compiler still has the diagnosed provider-schedule defect. This document does
not close B2 or supersede the final replacement gate.

## Evidence and owning boundary

The retained diagnostic cohort is
`docs/plan/evidence/initializer-graph-20261018T004428Z/`.
The unchanged ordering probe reproduces the prior failure with the current
ReleaseFast producer. The reachability probe adds one module imported only by
the provider factory, leaving the application imports and output oracle unchanged.
ReleaseFast and ReleaseSafe produce these results:

| Provider mode | Expected and observed application effects |
|---|---|
| Source dependencies | `LOCAL`, `PROVIDER`, `DONE` |
| Checked provider, original fixture | `PROVIDER`, `LOCAL`, `DONE` (Fast requalification) |
| Checked provider, factory-only module added | `DORMANT`, `PROVIDER`, `LOCAL`, `DONE` (Fast/Safe) |

Each application exits zero without stderr. The semantic checker exits one;
this is retained failing evidence, not an accepted application result. Exact
producer copies, installed runtime/stdlib identities, per-command fixture
snapshots, commands, traces and raw output accompany the failure. Checked-provider
admission must also be checked independently because the checker rejects the
output before its admission-trace assertion.

The defect spans these boundaries:

* `CheckedCompilationGraph` skips external executable nodes during import-edge
  construction and exposes initialization sessions only for source analyzers.
* Semantic packs retain import specifiers, but that table is not an authenticated
  executable graph of canonical target module witnesses. A text specifier alone
  cannot choose a runtime owner without a resolver admission transaction.
* `CheckedModuleOwner` authenticates package, physical module and generation,
  but contains neither outgoing edges nor initializer membership. Modules without
  bodies/globals can disappear from the executable unit catalog.
* `cpp_product_compile.cpp` prepends the dependency program's whole initializer
  list. The provider's factory entry determines that list even when the consumer
  imports a different public module. Merging flat lists cannot recover information
  already lost at this boundary.

## Compared designs

ECMAScript evaluates requested modules through module records and dependency
traversal; see the official [module specification](https://tc39.es/ecma262/2026/multipage/ecmascript-language-scripts-and-modules.html).
Go initializes dependencies first and specifies its own package ordering; see
[program initialization](https://go.dev/ref/spec#Program_initialization).
These illustrate two distinct contracts, not interchangeable implementations.

VJ already traverses source imports in declaration order and rejects cycles.
Preserve that behavior across source and checked representation: depth-first,
dependency-first postorder, with outgoing edges in source declaration order.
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

## Invariants and algorithm

1. Every referenced physical module has exactly one package/generation witness.
   Equal rows deduplicate only when ordered dependencies and initializers also
   match. A conflict is a before-effects admission error.
2. Every edge target exists. Every initializer resolves to an admitted body with
   exact module ownership, appears in one module, and preserves source order.
3. Initializing an application visits only its transitive static-import closure.
   Unused provider factory modules may remain stored but produce no effects.
4. The single scheduler derives the initializer list from that closure. Source,
   program restore, AOT and all runtime tiers consume the same derived list.
   A supplied flat list cannot override it and must match if serialized.
5. Iterative DFS uses unseen/active/complete states. Visit edges in recorded order,
   reject active targets, emit each completed module's initializers once. Complexity
   is O(V + E + I); no recursion, pointer ordering or hash iteration chooses effects.
6. Validate all rows, including unreachable retained rows, before publication;
   select reachable initialization only after the complete catalog is admitted.
7. Bounds are checked before allocation or integer arithmetic. Initially preserve
   the existing 1024-module ceiling; cap total edges and initializer observations
   at 1048576 and unique initializers at 65536. Malformed counts, dangling roots,
   duplicate ownership, cycles and tampered ordering reject atomically.

## Lifetimes, concurrency and failure

The compiler owns mutable staging records until successful publication. Published
graph rows own their values and require no analyzer, AST, resolver or module arena
pointer. A checked program retains the immutable graph through optimization,
storage capture, restored artifacts and runtime tier promotion.

Graph admission and schedule construction occur before user-visible effects.
Allocation failure publishes no partial root, unit catalog or runnable program.
Initialization executes serially through the existing scheduler and root model;
this decision introduces no parallel initializer executor. Existing error,
cancellation and shutdown protocols remain authoritative. A failed initialization
does not fall back to source execution, another schedule or a different tier that
repeats completed effects. Runtime session state, rather than shared immutable
artifact metadata, owns execution progress.

## Migration and acceptance

Implement and qualify the owning boundaries together:

1. Capture sealed module roots, ordered edges and per-module initializers,
   including semantic-only modules and explicit external public roots.
2. Carry exact records through unit/root publication, capture, optimization,
   codecs and restoration. Bump affected wire/artifact versions and retire old
   decoders rather than adding an adapter or another selector.
3. Replace dependency-list concatenation and provider flat-order merging with
   one admitted graph scheduler used for every product publication path.
4. Verify source/program/AOT differential order in Fast/Safe, reversed sibling
   imports, multiple exported subpaths, shared diamonds, empty re-export modules,
   side-effect-only imports and factory-only modules. Validate exact outputs and
   provider admission traces independently even on expected failure acquisitions.
5. Reject absent/foreign/mixed witnesses, dangling edges/roots, cycles, duplicate
   initializers, altered retained graphs and rehashed root tampering. Exercise
   bounded allocations and rollback. Requalify original diamond, declaration and
   generic ownership, core runtime/database, Express and Blog lifecycle controls.

This improves backend correctness and lets agents attribute effects to an exact
import owner. The graph belongs in the checked compiler/artifact contract; runtime
execution continues to use the existing scheduler. Complexity cost is one bounded
owned graph plus validation and transport across existing publication boundaries.
Expected performance improvement remains unknown. No Node comparison is authorized
by this diagnostic or design decision. B2 also requires portable template authority
and the full independent composition/invalidation matrix after this defect passes.

## Graph transport boundary

The first transport step is a strict owned graph section, not a complete program
artifact or a compatibility decoder. A VJIG1 section carries one full launch-root
witness and canonical module rows. Each row contains its full witness, ordered
outgoing witnesses and ordered initializer IDs. It is decoded only against the
admitted module/body metadata and independent storage initializer authority.

The 32-byte header carries magic/version, module/edge/initializer totals and zero
reserved words. A 96-byte launch witness follows. Each canonical row uses a
96-byte owner and two 32-bit counts before its 96-byte dependency witnesses and
40-byte initializer IDs. Strict ascending physical module IDs prohibit duplicate
or noncanonical rows. Aggregate counts, section byte budget, trailing data and
all per-row bounds are checked before allocating rows. Encode and decode use the
same module/edge/initializer ceilings as graph admission. Decode then invokes the
single graph admission algorithm and validates the exact root witness.

This codec alone proves bounded, structurally admitted graph transport. It does
not prove that incoming edges originated from a sealed source graph, bind a
public export to its semantic module root, or authorize a whole program artifact.
The enclosing construction/catalog transaction must bind these records and exact
storage authority, and artifact publication must compare that retained authority.
There is no fallback from malformed VJIG data to a source or flat-list schedule.

## Storage-bound publication transaction

Before allowing a reachable schedule to omit retained initializers, the complete
unit linker must collect initializer/module authority directly from deduplicated
immutable units. Re-admit the full graph against those witnesses and the complete
body/module metadata, check the exact launch witness and reachable entry owner,
then derive its schedule. A caller-supplied order must match that derived order.
Semantic-only module rows may have no body unit; all body-bearing units still
require exact module witnesses when participating in this transaction.

Only that linker transaction may construct an immutable initialization binding.
The complete source publisher accepts omissions solely with such a binding: its
full initializer set must equal the linked inputs' initializer set and its module
catalog must equal the published metadata. The selected order must equal the
binding's graph-derived order. Unbound manual omissions keep failing. The binding
owns the graph/root, survives optimization, and contains no source arena pointers,
runtime state, callbacks or new evaluator. All staging/allocation completes before
publishing the program. Initializer faults/cancellation keep the existing session
lifecycle; this introduces no retry or fallback schedule.

Until complete catalog/artifact transport can retain and independently derive this
binding, capture and artifact encoding of graph-bound programs must reject clearly.
They must never emit an apparently complete artifact after dropping graph authority.
Existing unbound explicit embedding and the still-unmigrated ordinary source path
retain their current strict all-initializer validation during this intermediate
step. This is not final ordinary-path or AOT acceptance. The temporary encoding
rejection must disappear with the complete graph transport replacement.

Acceptance at this boundary requires actual existing-runtime execution: a consumer
root skips an unreachable faulting initializer, a factory root reaching it faults,
shared module initializers execute once, body-free modules preserve reachability,
invalid initializer ownership/root/order reject before execution, optimization
retains the binding, and allocation failures never publish a partial program.

Review tightened the transaction before final qualification: the binding is owned
by the common linked metadata, rather than duplicated as source-program state.
It also binds the exact entry and complete body/package/module catalogs. Generic
table publication preserves it and validates the selected schedule and entry.
Retained graph-bearing inputs cannot omit it or strip it from a local layout.
Selected root tables cannot serve as the full raw initializer inventory; compose
complete units instead. Root metadata encoding also rejects until full graph
transport is integrated. This prevents an apparently valid graph-free publication
from losing dormant initializer authority through a retained complete owner.
