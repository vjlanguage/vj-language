# Package-owned construction authority

Status: confirmed root-cause analysis and staged implementation. The
independent package-plan replacement below is not implemented or accepted;
package-owner identity invalidation is now implemented as a prerequisite.
Logical global binding transport is implemented and undergoing qualification;
see [its decision](vj-logical-global-owners-2026-10-18.md). It does not replace the
aggregate source construction owner. This is the existing shared transitive
ownership blocker, not a newly counted blocker.

## Current evidence

`docs/plan/evidence/manifest-providers-20261017T203215Z/diamond-root-cause.json`
binds the real ordinary-command failure and both independently built artifacts.
The identical common/state.vj source declarations receive package b9401bc1... in
the left provider and0817c3f5... in the right. Both artifacts contain a complete
unit spanning multiple local semantic packages. Composition rejects duplicated
export identity before initialization or user output. The rejection is correct
for these inconsistent construction identities; weakening it is not a repair.

The new manifest provider admission exposes this previously unreachable boundary.
The full diamond remains failed. Individually built providers and smaller lower-
boundary controls do not accept independent shared source-package composition.

## Owning root causes

1. PackageTypedProduct::compute_identity hashes the entry and complete application
   resolution/source closure, then includes that closure digest in every package.
   A new importer therefore changes the identity of unchanged dependency C.
2. The historical `bind_source_semantic_functions` path numbered functions with
   counters in whole-program discovery order. The current construction boundary
   now derives IDs from sealed declaration provenance, concrete argument type
   identities, and enclosing lambda construction keys. The aggregate lowering
   owner still remains, but discovery order is no longer the semantic identity.
3. The historical `lower_checked_sessions_impl` path collected all local source
   functions and globals into one lowering job. The current admitted-graph path
   has moved to sealed construction units: each selected module unit is lowered
   separately and then linked transactionally. The remaining gap is higher in
   the owner hierarchy: a named package with multiple modules still shares one
   graph-wide instance catalogue and has no immutable package-level data-owner
   plan before those units are linked.
4. At the attributed baseline, outgoing unit references covered functions while
   global slots had only a flat Symbol-to-u32 map. The logical-global foundation
   now transports definition/import identity and exact placement maps. Ordinary
   source construction still produces one aggregate set of definitions; it does
   not yet construct independent package data owners or instance imports.
   Splitting current functions would still leave initializer/resource ownership
   unresolved.

The first owner-level repairs are complete: `PackageProduct::identity` now uses a
versioned canonical hash of its own package key, manifest (when present), and
each owned module's canonical path, source/external kind, source snapshot, and
sorted outgoing dependency witnesses for unmanifested source packages.
Manifest-owned source and external packages
share the authenticated manifest namespace, so provider/source and decoded
provider identities remain equal. Module inputs are sorted before hashing, so
incoming importer order does not perturb the identity. This is a necessary
invalidation boundary; together with the current module construction
units, `SourceConstructionPlan` now also seals a versioned package plan that
covers every unit exactly once and is rechecked during publication. The
remaining work is package-level data ownership for multi-module packages and
independent provider composition, rather than reintroducing a second evaluator
or compatibility path.

## Compared designs

Do not choose a larger provider, remove duplicated functions, weaken export
uniqueness, or rename C by its importing program. Changing package digests alone
would make overlapping mixed units visible; it would not create safe data owners.

Transactional repartitioning after lowering would require complete resource
provenance and old-to-new maps for every function/global/initializer/type/literal/
capture, opcode, terminator and root. Current tables do not provide that provenance.
It would also retain importer-dependent private lowering jobs and concrete generic
reachability. This is a high-risk migration, not a function-slicing shortcut.

Preferred boundary: seal independent package construction plans before executable
lowering, then lower complete data owners and derive the checked execution closure
through the shared linker. The existing private-job publisher can remain the body
publication mechanism if its inputs and cache keys become package/declaration/
instance identities rather than aggregate placements. No second evaluator is needed.

## Required invariants and unresolved design decisions

- Preserve the selected explicit-manifest/resolution contract. Define a package
  instance identity separately from the whole-program acquisition identity. Its
  content depends on its own checked declarations and outgoing dependencies,
  never incoming importers. Keep physical-instance/relocation policy explicit;
  do not silently equate different installed locations by display name/version.
- Build stable package-local declaration IDs from admitted module/declaration
  provenance, including lambdas and initializer roots. Source offsets require a
  bound source digest; generic concrete arguments require canonical type identity.
  Traversal-order next_symbol counters cannot be persistent semantic identity.
- Every global has a canonical GlobalID and declared owner. LOAD/STORE_GLOBAL and
  any global capture require exact logical relocation to that owner. No importer
  receives an independent copy of C's storage.
- Complete base data includes all checked globals, their types, initializer order,
  captures and literals. Whole-unit selection runs before global allocation and
  initialization. Dependency-topological initialization runs each owner once and
  propagates failure before main. All readers retain the same owner generation.
- Local type construction uses exact owned body/data/signature/host roots and
  imported nominal identities. Freeze mappings before private jobs execute;
  copying the importing application's entire type domain is not canonicalization.
- Generic execution is caller-specialized today. Before coding the new boundary,
  keep checked templates and concrete instances distinct. A stable base package
  cannot include a silently varying caller-discovered instance inventory.
  The logical-global decision selects checked template authority in the base
  package and derived concrete-instance units referencing base GlobalIDs. Exact
  canonical argument keys, portable template admission/serialization and package
  plan construction remain required design and implementation work.
- Every construction transaction is private and immutable before publication.
  Failures preserve prior inputs and expose no runtime owner. Deferred/concurrent
  jobs must not borrow mutable placement maps or the initiating caller's lifetime.
- Native baseline/JIT/trace/AOT consume one checked closure and existing value,
  scheduler, GC, host-effect and shutdown contracts. Fallback uses that closure's
  exact IDs/cursors; no compatibility selector or alternative runtime is introduced.

## Migration and acceptance before claiming closure

Define the missing global/template reference model and wire boundaries first.
Implement package-owned plans, lower complete units, then retire the aggregate
source construction owner after its replacement passes required gates. Preserve
historical source/capture behavior as evidence, not as a permanent adapter.

Acceptance must cover the existing ordinary two-provider diamond with C compiled
from source by both providers; independent mutable globals, once-only initialization,
function values, captures, parameterized-only libraries, cross-package global access,
nominal types and distinct generic specializations. Different importer order and
unrelated importer changes must not change C's construction identity or state.
Changed C source/data/dependencies must invalidate old products; conflicts and
partial or forged ownership must reject before effects. Run allocation/concurrency,
Fast/Safe, package, application, cancellation and actual-promotion controls on the
exact producer. Existing finite controls do not establish this broader acceptance.

Backend/automation benefit is correct independent package composition and shared
state. Agent benefit is inspectable package/declaration/data ownership and precise
invalidations. Placement is compiler package construction and checked linking,
not platform logic. Complexity cost and expected performance benefit are unknown
until the missing reference/template design is selected and implemented. No new
Node comparison or final-condition completion is authorized by this analysis.
