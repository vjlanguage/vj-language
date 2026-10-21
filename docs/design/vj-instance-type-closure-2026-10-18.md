# Complete type closure in frozen execution instances

## Evidence and owning boundary

The ordinary private-nominal provider constructs Box<T> and passes it to private
unbox<T>. Source execution fails during checked CFG call argument validation,
before effects: the parameter has a registered type identity/layout but its
representation cannot be recovered. The source, command and raw failure are
retained in private-template-composition-20261018T113836Z.

CheckedInstanceTypeView records explicit resolution requests and their top-level
outputs. TypeSubstitutionGraph constructs child types while resolving a root.
A lowering snapshot copies only the explicit-request memo and has no graph;
asking it for an already constructed child therefore looks like an unseen
source type. The existing snapshot test explicitly resolved the array child
before freezing and did not cover this boundary. First qualify the direct
root-only counterexample; the ordinary failure may expose further causes.

## Compared designs and decision

Do not reopen substitution in a frozen/deferred lowerer: it would add mutable
source-dependent work after publication. Copying only root mappings is
insufficient for aggregate and function signatures. Freeze the complete existing
substitution mapping and reachable output-type closure in the same instance
snapshot. Traverse each node once, including unaffected children, with the
existing type-edge schema, cycle handling and resource bounds. Do not create a
second type constructor, structural nominal fallback or layout-based equality.

The [LLVM context model](https://llvm.org/docs/ProgrammersManual.html#the-llvmcontext-class)
keeps IR types within their owning context and isolates concurrent contexts.
That ownership principle informs retaining one VJ destination arena and immutable
snapshot; the closure algorithm here is a VJ design inference, not a claim about
LLVM's implementation or measured VJ performance.

## Invariants, lifetime, concurrency and failure

The source-to-result mapping remains exact within one substitution environment.
Every reachable materialized output is an identity lookup, including children
not separately requested by discovery. Source mappings win only when consistent;
conflicting mappings reject rather than silently relabel a node. Truly unseen
source nodes still fail in a frozen view. No same-name, same-layout or compatible
signature rule grants nominal identity.

Source and destination contexts retain their existing compilation-generation
lifetimes. Snapshots borrow those type nodes and own their lookup table; they
cannot outlive the generation. Capture runs under the existing instance lowering
mutex. Snapshots have independent maps, no mutable substitution graph and no new
shared/global registry. Construction failure, malformed edges, conflicting
mappings or resource overflow makes the snapshot failed and prevents executable
publication. No source parsing, execution fallback or weaker CFG check is added.
Scheduler, GC roots, host effects, cancellation and shutdown remain under their
existing owners.

## Migration, placement and acceptance

Extend the existing substitution graph with read-only complete-resolution capture,
then use that capture when freezing the existing instance view. Retain source
and package callers on the same collector, type graph and CFG path. Remove the
root-only snapshot assumption; do not retain an alternative selector.

Require a root-only function/array counterexample before/after, unaffected nested
children, recursive/shared type closure, and unseen-source rejection. Qualify the
ordinary private-nominal case through source, checked source, program and AOT in
Fast/Safe. Private state, private generics and generic captures are additional
composition populations, not a claim of the complete package contract. Requalify
the earlier eight dependency cases, six portable cases, product/database and
representative service and re-export paths on frozen inputs. Retain failures and
source-drifted runs as diagnostics. No new Node comparisons are permitted.

This belongs in compiler type specialization: it enables backend/automation
libraries to compose generic containers and private functions without exposing
implementation details. Agents retain one checked type authority and a precise
failure boundary. Complexity is a bounded graph walk and snapshot membership;
expected performance improvement remains unknown. Broader nominal/binder,
package invalidation, lifecycle, owner retirement and tier acceptance remain open.

## Follow-on nominal binder publication

The first complete-closure build passes the root-only snapshot test and ordinary
private-nominal source/repeat/program construction. Its semantic-interface build
then fails because a source binder has no canonical declaration variable.
Struct scope and direct generic fields create separate fresh variables; unlike
function/impl parameters, nominal parameters are not registered in the existing
SemanticDeclarationCatalogue. Do not infer missing binders from names in the
package publisher or weaken its declaration-variable proof.

Create each AST declaration parameter once in that same source catalogue before
collecting its declaration. Functions, structs, enums, impls, interfaces, aliases
and retained methods share that factory. Type-parameter scope bindings, struct
fields and enum payloads must reuse those exact variables. Existing function and
impl sites also use the factory, removing duplicate creation logic. AST parameter
addresses are generation-local keys; two equal spellings in different declarations
remain distinct. TypeSubstitutionGraph and package rows retain existing binder
and module-generation checks. This adds no package wire representation or runtime.

The owner analyzer/type arena retains variables through publication and lowering.
Collection and signature resolution remain sequential under existing compiler
ownership. Missing names/allocation/publication conflicts report a semantic error
and cannot publish an executable package. Packed signatures retain their own
admitted reader-owned variables; the importing analyzer does not recreate them.
Require the original private-nominal provider through checked/program/AOT,
canonical generic field identity, equal-spelling distinct declaration controls,
and the applicable generic/nominal source and package regression gates. Broader
coverage is unproven until those cases run.

## Private nominal declaration ownership in the reader

After canonical binder publication, privateNominal source, provider program and
semantic-interface production pass. Checked-source consumption then rejects Box
because the reader restores private function/global/enum declaration metadata
but synthesizes struct/interface/alias metadata only for public exports. A private
nominal used inside an exported generic body needs the same admitted declaration
anchor; it does not become a public API or a second executable body.

Restore metadata for every supported declaration-backed symbol through the
existing synthesis routine, require its exact retained declaration kind, offset
and store membership, and attach struct/enum types to that same declaration in
the common reader membership pass. Keep actual enum metadata decoding and public
export rules unchanged. Source-independent type admission must still reject
missing, mismatched or foreign owners. No source body is reopened or synthesized
and no source-level compatibility adapter is added. Require the original private
Box package/replays, private/public nominal regressions and reader membership
negative controls before claiming this scope accepted.

## Complete structure-method ownership certification

Expanded ordinary semantic controls find two pre-existing publication failures:
siblingImplicitReceiver and receiverAliasRead. The archived predecessor fails
both with the same foreign-body diagnostic. The checked compilation graph
already owns structure and implementation methods, but PackageTypedProduct's
expected-body visitor traverses implementation methods only. Legitimate structure
summaries are therefore rejected as foreign. This is a declaration-inventory
defect before lowering, not a runtime receiver or optimization defect.

Use the same recursive declaration-list visitor for structure methods. Every
executable method must have exactly its checked owner and a validated summary;
missing summaries and summaries keyed by foreign declarations still reject.
Do not omit summaries, exempt methods from certification or introduce a second
package path. This matches the existing graph containment boundary. Metadata and
borrowed declaration lifetimes remain within the checked compilation generation;
publication remains sequential and failure prevents executable publication.
No runtime state, host effects, GC roots, cancellation or wire schema changes.

Add a real checked module with an uncalled structure method to the package-seal
unit fixture. Require successful sealing plus missing-summary and foreign-owner
rejection controls, restoring the fixture between attempts. Requalify all 32
ordinary semantic cases through source/program/AOT in Fast/Safe, including the
original two failures, and the expanded package/regression populations on the
same frozen inputs. Failed prerequisite builds must leave dependent replay
checks explicitly not run. This compiler correction enables ordinary backend
data types and keeps agent diagnostics at the exact owning boundary. Complexity
is one existing visitor branch; expected performance improvement is unknown.
Broader package correctness, lifecycle and final acceptance remain open.
