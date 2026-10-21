# Source construction units before CFG lowering

Status: replacement in progress, not accepted. The explicit-unit checkpoint is the
baseline. Independent package construction B2 remains open. The ordinary shared
source diamond passes19 supporting commands then rejects duplicate dependency
export identity; package IDs depend on incoming importers and local source resource
construction remains mixed.

## Decision and comparison

Replace mixed source resource construction at its owning boundary. Collect concrete
instances once from the complete checked graph, then construct unit-specific type,
global, callable and lambda placement domains before lowering any CFG. Do not copy
or slice executable tables afterwards. Do not assign new package hashes alone.

Rust collects monomorphic items before partitioning stable module code and concrete
instances into codegen units ([official guide](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html)).
LLVM separates global definitions and declarations ([language reference](https://llvm.org/docs/LangRef.html#global-variables)).
The VJ design implication is shared checked instance authority with separate immutable
construction domains and exact imports; neither a private evaluator nor caller-owned
copies of dependency data are needed.

Stable source-module units own their nonparameterized declarations, globals,
initializer order and lambda/resource pools. Concrete generic instances use derived
units referencing the canonical base data owner. Semantic-only type/template modules
need no fabricated executable entry. Each unit gets the existing explicit unit ID;
independent package generation remains a distinct required replacement step.

## Boundaries and invariants

- Semantic admission still checks the entry's full transitive static-import graph,
  including uncalled bodies, before effects. No body is rechecked in a second owner.
- One instance collector owns canonical concrete types and checked callable facts.
  Unit construction borrows it through a pinned graph/generation. It does not mutate
  the collector's reference or substitution state to assign local placements.
- A unit selects exact source function and initializer indices. Its named function
  slots are dense local rows; every other referenced callable is an explicit import
  token backed by a logical FunctionID. Lambdas remain with their lexical instance.
- Frozen instance views translate callable placements into a private snapshot.
  Translation preserves declaration and concrete signature facts, fails on missing
  mappings/overflow and cannot change another unit's snapshot.
- Global slots consist of exact owned definitions and required imports. Only owned
  declarations publish initializer CFG or storage definitions. Imported descriptors
  carry type/GlobalID evidence and acquire no independent mutable storage.
- Type capture roots include selected signatures, concrete arguments, selected body
  discovery, initializer views and imported global types. Unrelated body/type/literal/
  capture resources must not enter that construction domain.
- Deferred named/lambda jobs use the selected instance's private placements and
  type roots. The shared publisher and typed CFG loop remain the only authorities.
- All unit identities, global definition/import bindings and callable origins are
  sealed before complete closure publication. Full closure linking resolves exact
  imports, deduplicates complete owners, rejects conflicting generations and admits
  runtime state once. No unit alone is a runtime execution certificate.
- Initialization follows admitted graph order, independent of physical unit/body
  placement. Explicit program entry and initializer schedule must be retained across
  source, program and AOT transport. Artifact layout must not infer these from a
  convenient first function or unit.
- Compilation views contain source/type pointers but no heap handles or live host
  resources. Their graph/instance owners outlive every deferred job. Unit views are
  immutable after publication; private construction failure exposes no partial owner.
- GC, scheduler, host effects, cancellation, shutdown and tier fallback retain the
  same checked program contracts. No execution selector or alternate VM is added.

## Implementation sequence and acceptance

Implement the unit constructor using the existing CFG lowerer, with frozen callable
placement snapshots, selected function/initializer roots and imported global slots.
Then wire source-module and generic-instance plans into ordinary compiler publication
and retire the ordinary mixed construction job. Persist explicit entry/initialization
facts where layout no longer determines them. Complete importer-independent package
generation and package-owned semantic/template admission before claiming B2 closure.

Require selected-unit tests covering cross-unit direct calls, function values, generic
instances with equal signatures, lexical lambda captures, shared mutable globals,
initializer-once and ordered failure propagation. Poison unrelated roots/resources
and prove absence from units; test reversed placement and fresh source owners. Reject
missing/forged placements, duplicate definitions, malformed imports and overflow.
Sample allocation rollback/retry and concurrent deferred publication without assuming
exhaustive OOM coverage.

Accept ordinary source/program/AOT, exact package/interface pairings, stale input
invalidation and the original independently compiled provider diamond with no oracle
weakening. Run guarded Fast/Safe and representative service/cancellation/promotion
checks on the exact producer. Until ordinary unit construction and the full original
gates pass, implementation-boundary tests are incomplete engineering evidence only.

Backend/automation benefit is independent composition with shared state; agent benefit
is inspectable ownership and exact invalidation/failure boundaries. Placement is the
compiler and checked linker. Complexity/performance improvement remain unknown. No
new Node comparison or completion percentage follows from this work.

## Initializer-only ownership and callable authentication amendment

The first core acquisition failed at metadata validation: an initializer-only
unit used row zero both as an initializer and as a launch entry. The invariant
rejecting an entry that is also an initializer was correct. Storage construction
must represent absence of a launch entry with UINT32_MAX; no synthetic function
or exception for initializer execution is permitted. Function admission still
validates all bodies. Product launch admission explicitly rejects missing entry.
Table wire version5 and artifact21 distinguish this representation from preceding
formats. Unit-only encoding retains the absence of entry; a complete program must
supply an owned entry before execution.

Source construction now selects an optional owned named entry. Complete linking
accepts an explicit logical entry and exact initializer schedule, independent of
physical unit placement. The schedule must be a permutation of precisely the
owned initializer set; missing, repeated and invented rows fail before publication.
Canonical linked tables retain that final schedule through existing transport.
The independent-unit artifact catalog still needs integration with this explicit
program schedule before ordinary product migration can be accepted.

Review found that range validation alone allowed same-signature generic imports
to exchange concrete targets. Admit one immutable collector-wide callable catalog
from exact sealed declaration authority and canonical argument construction keys
before lowering. Validate imported placements against exact logical IDs. Existing
external tokens must match the admitted external program's exact callable order.
The catalog pins the instance collector and any admitted external owner; source
graph/type arenas must remain pinned by the compiler transaction and deferred
source owner. Construction runs synchronously without concurrent mutation of its
collector. Frozen reference snapshots do not retain caller-mutable vectors.

Require a swapped same-signature import rejection, exact observed runtime call
targets, entry-last physical order, initializer-only unit encoding and missing
launch-entry rejection. None of these boundary checks alone closes B2 or provides
new performance acceptance.

## Construction catalog execution-order transport

Before ordinary source-unit integration, extend the immutable construction catalog
with an optional exact logical ExecutionOrder. VCU3 has a96-byte fixed prefix:
magic/flags/unit count/initializer count, primary package, logical entry, reserved
bytes; ordered40-byte initializer identities precede framed complete units. The
explicit-order flag distinguishes construction-only catalogs without launch facts.
No old VCU2 decoder remains. Bounds, unknown flags, reserved bytes, repeated or
missing initializer declarations, unowned entry and wrong primary all reject.

Artifact capture derives order from its admitted product's logical layout, not a
unit's first row. Reconstruct the complete closure with this exact order before
comparing canonical tables and metadata, and persist it for source-free replay.
Artifact restore must pass the decoded order through the same checked linker.
The raw unit-link API accepts the same optional order. Legacy embedding defaults
are derived once from an actually present first entry and owned initializer rows;
a construction-only catalog cannot fabricate an entry. Unit tables alone remain
nonexecutable. Full closure admission checks the launch ABI and all function/type,
host, root, relocation and resource invariants as before.

Acceptance includes main-last source-unit program/AOT replay after source release,
exact imported targets, shared global initialization once, malformed order and
rehashed artifact negatives, as well as existing complete-unit integrity tests.
This transport step does not establish independent package generation or ordinary
compiler unit construction.

## Eager body registry lifetime correction

The final lifetime oracle failed after clearing all fixture plans. Inspection
identified a strong cycle in component freeze: SourceProgram owns its executable
body registry; that registry retained an eager body through an aliasing shared_ptr
whose control block owned SourceProgram. The named source-unit initializer makes
this path observable and retains the complete linked source/instance generation.

Publish an independently owned immutable eager CheckedFunctionTables snapshot to
the existing registry, reusing an already published materialized snapshot where
present. Do not register an alias to the enclosing source. The registry still has
one published body/job per logical identity and does not gain a second evaluator,
selector or mutable table authority. Later freeze sees the existing publication
and reuses it. Table literals, captures, types and host effects remain governed by
the source/component contracts; the snapshot contains numeric checked metadata,
not live heap or host-resource ownership.

Freeze holds the existing publication lock during selection/copy. Failure to
allocate the immutable snapshot aborts private component publication; source CFG,
body facts and execution state remain unchanged. No new lock order or background
worker is introduced. The existing registry generation and allocation retry rules
still apply. Accept only when the compiler, collector and catalog weak references
expire before artifact replay, existing allocation-retry tests pass and guarded
Fast/Safe component/runtime checks pass. This is a lifetime boundary correction,
not full shutdown or GC acceptance.

The existing PublicationView holds body/fact locks across freeze, serializing
same-source concurrent freeze. Use that lock to select and retain one independent
eager snapshot in the existing materialized-body catalog. This also keeps the
provider and published payload identical if allocation fails between provider
registration and body publication. Do not accept arbitrary equal-but-distinct
body pointers at the registry boundary. Test two synchronized first freezes and
allocation interruption after provider registration, then verify retry reuses the
same payload and source weak references expire while the registry remains alive.

## Ordinary compiler migration transaction

Replace the ordinary aggregate lower/publish call, without a selector or fallback
to mixed lowering. Share the existing checked-session inventory with embedding
lowering, collect concrete instances once, and root closed nongeneric declarations
so module base units have a stable body inventory. Templates and erased signatures
remain semantic-only unless a concrete use is admitted. Partition before type/CFG
construction: one base per module, and one derived owner per concrete generic
instance. Globals and their initializer/lambda resources belong only to the base.

Use discovery bindings to select global imports by canonical declaration, retaining
only matching aliases. Derive the existing declaration GlobalID once and preserve
Definition/Import roles during identity binding. All unit layouts and exact callable
imports must exist before one final shared linker admission. No unit is launched or
independently evaluated. Deferred jobs retain their own graph and collector; private
failure discards the whole transaction and cannot expose host effects. Compilation
is synchronous; published units and placements are immutable. Existing publication
locks and scheduler/GC/host contracts remain unchanged.

The initial migration retains the existing local graph initialization schedule and
records a logical entry independently of physical layout. Dependency composition
must subsequently preserve provider execution order and exact module ownership,
including initialization-only modules; that cross-provider matrix is not accepted
by local partition tests. Independent package generations remain a separate open
root cause. Unit identities bind the sealed package generation, canonical module
path and exact selected construction IDs; importer independence cannot be claimed
while package generation still includes the importing closure.

Require ordinary CLI source/program/AOT with module-shared mutable state, generic
specializations, lexical lambdas and function values, plus Fast/Safe core controls.
Preserve the original diamond oracle and retain its failure until all source,
artifact, mutation and initialization cases pass. Source edits make previous
producer evidence historical. No performance comparison is authorized by this step.

The ordinary artifact writer must forward its admitted logical entry and initializer
order when canonicalizing complete units, before optimization. Storage units remain
launch-independent. Omitting this order is an actual failure once no leaf fabricates
an entry, not a reason to restore entry inference. Provider schedules are merged as
a bounded DAG of adjacent order constraints with deterministic first-observation
ties; duplicate schedules initialize shared identities once, compatible shared
suffixes remain valid, and cycles or repeated owners within one provider reject.
This preserves each provider's explicit schedule; full local/provider module
interleaving still requires exact module ownership and separate acceptance.

Ordinary generic closure qualification exposed an early snapshot: placed views
were frozen before lazy named/lambda signature and environment construction had
resolved their concrete child types. Freeze only after all selected type/signature
and capture-shape discovery, immediately before eager initializer CFG lowering.
Deferred descriptors borrow original views only inside the private transaction;
replace every descriptor with its frozen placed view before publication. No lazy
substitution, unknown-type fallback or runtime mutation is permitted. The collector
and type arena stay pinned; allocation failure discards the unpublished owner.
Require generic closure returns, nested arrays, function values and all original
unit placement/resource tests through source/program/AOT, in both build modes.

The real Blog program build then failed canonical admission after all lazy bodies
materialized. Root cause: optional runtime helpers encode array layout as layout+6
in host_result_type_index, but common relocate_function_types handled only ordinary
aggregate host completions and variants. Relocate this tagged source layout through
the same canonical source-node/destination-layout map; preserve primitive tags0--5
and reserved invalid tag6. Reject invalid layout and overflow before publication.
Match host contracts by both module and operation, as shared host admission does.
No new field, wire format, evaluator, or artifact exception is needed.

This fix belongs to the common table linker used by source publication, deferred
bodies and canonical artifacts. Source/target graphs and plans are immutable and
borrowed synchronously; the copied instruction is private until all relocation and
admission checks pass. Failure discards it and cannot change the source or host
state. Require a source-array layout1 to destination-array layout2 permutation for
all four optional operations, unchanged primitive tags, invalid-layout rejection,
and the original Blog program/AOT and service contracts on the current producer.
