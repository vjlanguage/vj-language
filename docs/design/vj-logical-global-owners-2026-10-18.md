# Logical global storage ownership

Decision recorded before implementation. The package capability now retains the
admitted owner GlobalIDs and their linked physical slots, and the logical-global
regression verifies that importers share the defining package's slot. Independent
package data allocation and the original shared-source diamond remain required
gates; no final condition or blocker is accepted by this decision.

## Current failure and design comparison

The current public-roots checkpoint retains19 successful support commands followed
by an ordinary shared composition rejection. Both providers give identical C source
different package identities and retain mixed local-package storage units. Global
slots have no portable declaration identity; the table linker adds numeric storage
bases to LOAD_GLOBAL/STORE_GLOBAL. This cannot represent shared foreign data.

[LLVM global variables](https://llvm.org/docs/LangRef.html#global-variables)
separate declarations from definitions. A declaration describes a referenced global
without defining its allocation. [Rust statics](https://doc.rust-lang.org/reference/items/static-items.html)
retain one static allocation across generic monomorphizations. VJ adopts these two
ownership properties: imported data is a typed logical reference; each admitted
GlobalID has one definition and one runtime slot. VJ does not adopt LLVM linkage
interposition or Rust's concurrency/type semantics through this comparison.

Rejected designs: copy foreign globals into each instance, deduplicate a function
while leaving its data behind, infer data ownership from a function's placement,
or weaken overlapping generation rejection. Complete equal units remain selected
once, and conflicting/partial owners must reject before effects.

## Identity and construction boundary

A GlobalID is a package identity and package-local declaration symbol in a separate
typed namespace from FunctionID. Source binding uses exact checked module and
variable declaration provenance, bound by the sealed source package generation.
It must not depend on executable body placement or the number of concrete generic
instances. The existing importing-closure-dependent package identity remains an
explicit migration defect; the new global namespace does not claim to fix it.

A construction table has one GlobalBinding for every local global type slot:
GlobalID plus definition/import role. Local aliases share the same binding slot.
The local type slot permits checked LOAD/STORE validation; an import does not
allocate runtime storage. All globals remain uninitialized construction values,
as already required by checked table admission. Initializers are executable roots,
not serialized heap values.

Before executable publication, select complete units, collect unique definitions,
resolve every import to a definition with exactly equivalent canonical type/storage,
then relocate every global access through the logical binding. Assemble runtime
global tables from definitions only. Unknown definitions, duplicate data owners,
wrong types or incomplete binding dimensions fail atomically before execution.
Global captures already access globals through LOAD/STORE; local capture descriptors
continue to describe local environment cells and do not become data-owner aliases.

## Generic and lifecycle ownership

Selected policy: a base package owns its checked templates and global definitions.
A derived concrete instance owns executable specialization and imports the base
GlobalIDs; it never allocates another copy of those globals. Portable template
serialization, canonical concrete argument identities and independent package
construction are still required implementation work. This data binding change does
not introduce an erased evaluator or claim generic artifact composition acceptance.

Binding tables, data placement maps and selected unit generations are immutable
before publication. Synchronous link borrows caller inputs; published sources and
private/deferred jobs retain owned mapping storage and source generations. Nested
placement composes exact maps rather than rebasing imported data as a new owner.
Failure exposes no new runtime and preserves earlier inputs. Existing compiler
allocation failure propagation remains in force.

Initialization runs the selected owners' existing ordered root list once. This
change must not invent dependency initialization order from all body references:
independent package plans must supply their checked dependency-topological order.
The shared-source once-only initialization gate remains open until that construction
owner is replaced. Runtime globals remain in the common GC/root model; cancellation,
shutdown and all native/JIT/trace/AOT fallback paths consume the same admitted slots.
No additional scheduler, runtime, compatibility adapter or environment selector.

## Wire and migration

Canonical units persist complete global binding roles and identities. Change the
unit format and checked artifact version; reject prior formats without an adapter.
All bytes, row counts, role tags and reserved bytes are bounded/validated before
publication. Equal-generation comparison includes the complete data binding table.
The artifact execution projection must still equal the derivation from full units.

Integrate checked source declaration binding, ordinary source/dependency linking,
unit capture, unit decode/link and artifact replay. Anonymous embedding fixtures may
use explicit content-derived test identities; a named compiler package cannot
silently invent physical-slot global identities. Preserve the original mixed-owner
failure until independent package construction is implemented and fully qualified.

## Acceptance

Require real linked execution where two callers import one mutable global, share
updates and execute the defining initializer once, including owner order changes
and source/program/AOT round trips. Imports must contribute zero extra runtime
global slots. Test missing owners, duplicate definitions, wrong canonical types,
malformed/truncated roles, incomplete tables, old formats, conflicts and allocation
failures. Global lambda access and deferred/nested map placement must retain exact
bindings and pinned lifetimes. Run Fast/Safe core groups, representative services,
semantic/artifact/invalidation and actual promotion on the exact current producer.
Keep the original two-provider C-from-source diamond mandatory. No new Node
comparisons before the full replacement correctness gate. Performance effect is
unknown; no improvement estimate or acceptance percentage is inferred.

Backend/automation benefit is shared package state with precise invalidation.
Agent benefit is inspectable declaration/data ownership and exact binding failures.
Placement is checked compiler construction and linker transport. Complexity cost:
one immutable binding per local global view, a definition map per link and exact
placement maps retained for deferred bodies. Quantitative cost remains unmeasured.

## Definition authority and current qualification

Each definition package must be admitted by the unit's explicit body package
catalog. Imports may refer outside it. The authenticated closure checks the same
boundary independently; a foreign definition cannot satisfy another package's
import by asserting its identity. Data-only units remain unsupported until an
explicit package catalog replaces this nonempty-body construction requirement.
Bindings are part of the canonical tables, so copied import-bearing tables cannot
bypass the executable publisher's rejection. The runtime projection contains only
resolved definitions; retained construction units preserve imports and definitions.

The first Fast invocation built the product and passed initial logical-global
execution controls, then failed the existing nested-placement assertion requiring
a numeric global offset. The replacement assertion now uses the exact immutable
composed map. Runtime module state allocates one typed domain per package owner and
routes imported physical slots to that domain; root enumeration covers each domain.
The current product and manifest-provider diamond qualify this owner-domain slice.
Nested deferred placement, generic data owners, and the complete invocation and
required gates remain open.
