# Canonical value layout and execution boundary

Date: 2026-10-09
Status: layout, frame/construction, frozen metadata, resource classification, initial typed heap and JSON materialization implemented and component validated; product
representation replacement and performance acceptance remain incomplete.
Scope: selected C++ product. Rust implementation files remain outside this work.

## Decision evidence

The uninstrumented product used 0.144009/0.148211 ms CPU per source/artifact
response against Node 0.028040 ms in one 15-second round. That is approximately
5.14x/5.29x, not stable acceptance. Evidence is retained under
`../plan/evidence/telemetry-sustained-1791518984452312000/`.

The subsequent diagnostic acquisition is
`../plan/evidence/telemetry-sustained-1791520229725572000/`.
All 582,212 responses were independently replayed. A sampler process envelope
was authenticated against the server's PID/start identity and contained within
the client load window. The sample has 1,478 main-thread observations. Residual
tree counts partition those observations without counting nested frames twice:

| Sample category | Observations | Fraction of observations |
| --- | ---: | ---: |
| JSON codec and materialization | 368 | 24.9% |
| Recognized string helper | 66 | 4.5% |
| Aggregate primitive | 140 | 9.5% |
| Boundary top frame | 263 | 17.8% |
| Other execution, including generated code | 293 | 19.8% |
| Other transport, host or collection | 348 | 23.5% |

These are stack observations, not measured exclusive CPU durations. Symbol
visibility affects attribution. Execution categories include useful application
work. The source also shows repeated UTF-8 scans, but this sample does not
support prioritizing string helpers as the sole explanation or sufficient fix.
The earlier sample with only two observations was explicitly rejected and
retained. Documented `sample -mayDie` symbol preload restored useful acquisition
in the next run; that observation does not prove the sampler's internal failure
mechanism. Sampled runs are excluded from performance scores.

The separate allocation diagnostic records 1,115 logical allocations per
32-event response, including 343 variants and 251 records. These are not malloc
counts. Current JSON parsing first creates a yyjson document, then recursively
materializes heap variants, JsonField records, keys and arrays into ValueStore.

## Confirmed architectural constraints

The selected source producer's `CheckedExpressionCfg::value_type` lowers
records, arrays, variants and bytes to `VJ_CPP_SCALAR_HANDLE`. The execution
`Function::value_types` table distinguishes scalar carrier categories, while
operation instructions separately carry layouts. This preserves source
checking, but does not carry each aggregate SSA value's complete layout and
representation through the execution interface. Parameters and completion
types in the scalar CFG ABI likewise use scalar categories.

The source owner already retains exact per-value and per-local canonical type
words in `CheckedTypeTransferResult`. `CheckedProgramSession::prepare` uses
some of those facts for indirect-completion binding, but its final scheduler
bootstrap passes scalar function views and signature/result IDs, not the full
per-value layout tables. The replacement should consume these existing admitted
facts and checked graph; rediscovering types or introducing a second nominal
authority would duplicate work. The missing boundary is machine representation
and its propagation into execution, not absence of static type information.

Every activation value currently occupies one uint64 payload slot. Consequently
a full-width enum tag plus full-width integer/float payload cannot be stored
inline there. JsonValue scalar alternatives are heap variants. Aggregate
access passes through heap helpers, and opaque handles/host operations prevent
native compilation from seeing ordinary record fields as typed SSA data.
Binding callbacks removed lookup and dispatch work, but retained this model.

These are verified source constraints and plausible common causes across
construction, access and collection. They are not proof that one mechanism
accounts for the entire 5x gap. The next replacement must address those shared
constraints rather than select another isolated helper optimization.

## Mature mechanisms and applicability

| Mechanism | Mature implementation | VJ transfer and cost |
| --- | --- | --- |
| Scalars and tags in value storage | [Lua TValue source](https://www.lua.org/source/5.4/lobject.h.html) | Keep numbers/booleans inline rather than allocate a wrapper for every scalar alternative; larger values need more than one word |
| Recursive enum containers holding values | [serde_json Value](https://docs.rs/serde_json/latest/serde_json/enum.Value.html) | Arrays contain enum values; a Bool/Number alternative does not itself require Box. Its exact Rust size/ABI is not a VJ requirement |
| Aggregate argument decomposition | [Go internal ABI](https://go.dev/src/cmd/compile/abi-internal) | Preserve field layouts and pass components through a canonical frame/register convention; that ABI is internal and unstable, not a wire format |
| Native object construction | [V8 JSON parser source](https://chromium.googlesource.com/v8/v8.git/+/364f4e94fc9cf01d73e497f81319b0ae07b75876/src/json/json-parser.cc) | Construct the runtime's canonical representation directly; preserve VJ duplicate-key/order/error contracts rather than copy JavaScript semantics blindly |
| Promote aggregate components to registers | [LLVM SROA](https://llvm.org/doxygen/SROA_8cpp_source.html) | Keep nonescaping aggregates visible to optimization. SROA cannot remove arbitrary opaque heap-helper calls; VJ must expose the representation first |

Inline values increase frame/array stride and copying costs. A register ABI
needs spill/root publication rules. Parsing directly into canonical values
requires transactional allocation and failure handling. None of these costs
can be hidden behind a prepared benchmark lane.

### Managed-call and native-capability boundary

The selected host schemas expose token/count fields for database, transaction,
key and route-index nominal records. Their real authority is attached separately
as NativeResource (for example DatabaseResource or DatabaseTransactionResource),
then checked by kind and concrete owner. Copying their public fields into inline
words would lose that authority and lifecycle. Data-record decomposition therefore
cannot itself define an opaque host-resource representation. Before product
switching, authenticated host nominal bindings must select an opaque reference
representation, retain exact owner/generation/capability validation, and reject
source construction of a resource authority. Layout equality, names and token
integer values cannot confer that authority. The resource layout classification
component is implemented below; authenticated host construction/use, typed heap
and ordinary product integration remain incomplete. No field-only compatibility
bridge is selected.

Official mechanisms inform this boundary without selecting their exact ABI:
[Go cgo.Handle](https://pkg.go.dev/runtime/cgo#Handle) keeps the managed value in
an owner-side handle table and requires explicit invalidation when foreign code
no longer retains it. The benefit is transporting identity rather than copying
pointer-bearing representation; the cost is a table entry and explicit lifetime.
VJ must additionally preserve checked nominal identity and stale-generation
rejection rather than adopting Go's invalid-handle panic contract.
[.NET SafeHandle borrowing](https://learn.microsoft.com/en-us/dotnet/api/system.runtime.interopservices.safehandle.dangerousaddref?view=net-9.0)
retains a resource across native use and pairs successful retention with release.
The transferable rule is a scoped borrow/accepted-work lease whose release cannot
race native use. Its reference counter/API is not a proposed VJ ABI. VJ resource
close, task cancellation and construction rollback still need explicit outcomes
and ownership of pending native work before product admission.

Managed call setup must retain caller/callee registrations in one collection
owner, check an exact canonical function signature, and transfer complete typed
argument ranges directly. Parameter maps may initialize both local and SSA ranges
without boxed argument vectors. Setup validates all mappings and prepares private
call storage before changing frames. A pending receiver becomes uninitialized
only after argument transfer succeeds, including when the receiver was an input.
Return publishes a complete checked result into the caller before retiring the
callee root registration. Rejection/cancellation publish no result. Void returns
have no result carrier; discarding a non-Void return still validates its shape.

One frame has one active registration and one incoming/pending-child call. A call
retains both tokens; dropping an active call cancels its pending descendant chain
without source execution, allocation or recursive native calls. Retiring a frame
clears initialization before unregistering, so stale raw component reads fail.
Suspension retains the call and both registrations; real Task outcomes, closure
environments and native callback dispatch remain separate integration gates.

`component_call.hpp` implements this component-level managed transfer/return
contract. It validates canonical function signatures and fresh callee argument
maps, transfers multiword ranges, and tracks one incoming/pending-child link per
registered activation. It retains both registrations until return/cancellation.
Cancellation validates the descendant chain before retiring it deepest-first;
the destructor cancels unfinished work. Successful return transfers a checked
result before clearing/unregistering the callee. Retired frames have no initialized
values; only one active registration may own a frame. Real scheduler Task outcomes,
closure captures and checked body-to-frame binding remain unimplemented here.

Activation and call-object allocation remain; no allocation-free call or
performance improvement is claimed. Frame-range and call-map preparation have
now moved to immutable metadata owners as described below. Component tests cover argument/receiver overlap, errors before
publication, exact return shape, discarded/Void results, pending collection,
fresh nested result handoff and a 256-call iterative cancellation chain. This
does not qualify source/artifact/native execution or host-resource lifetimes.

### Frozen body/frame/call metadata

`ComponentFrameLayout` owns immutable value ranges and retains its exact checked
shape owner. Activations retain that shared descriptor rather than copying ranges
or resolving type words. The old frame factory accepting raw type-word tables is
removed. `ComponentCallSite` freezes canonical signatures, argument and result
shapes, unique formal destinations and complete binding once. Call entry accepts
only the exact frozen caller/callee layouts, checks initialized arguments and
uses the retained transfer map. Per-call map/bound vectors and signature-shape
inference are removed; fresh-frame and reference/root-owner checks remain.

`CheckedComponentProgram` retains an admitted immutable CheckedSourceProgram and
derives every function layout from its solved per-SSA/local facts. SSA ranges
precede local ranges; local_base is the admitted SSA count. Signature/completion
words retain the same canonical graph domain. Synchronous direct-call sites bind
actual caller instruction/target indices and initialize both a formal's local
range and its optional SSA range. Function-operand identity is retained in the
descriptor and must still be checked by the execution owner; a frozen type
signature does not authorize a rebound target. Async direct-call bodies currently
fail with an explicit missing Task-boundary diagnostic rather than selecting a
different executor. Indirect/closure/host dispatch and native-resource policy
remain pending. This owner is not yet used by ordinary product publication.

The admitted-body fixture test runs real publish_tables validation, freezes its
solved facts and direct site, invokes registered component frames, checks both
formal destinations and returns through the admitted callee terminator. Its
fixture function-identity encoding is controlled test data, not product ABI
acceptance. Tests also retain descriptors across producer-owner retirement and
reuse one frozen site across the deep-call cohort. Neither these fixtures nor
source-pin records qualify ordinary VJ parsing, artifact compatibility, native
emission or comparative performance.

## Selected replacement boundary

Introduce a canonical checked value shape retained from source checking through
artifact loading, execution admission and native lowering. A shape records its
nominal identity, scalar components, byte/word offsets, alignment, variant
alternatives, reference-bearing components and copy/mutation policy. It is
owned by the immutable admitted program/layout registry, never frontend pointers.

### Implemented component boundary

`engine/cpp/include/vj/checked_value_layout.hpp` now derives immutable word
layouts from the existing admitted CheckedTypeGraph. It retains the complete
graph, computes record field offsets and discriminator/payload ranges, and
propagates reference presence without flattening every nested field. Iterative
dependency traversal breaks recursion at array/function/task references and
rejects infinite by-value cycles. Checked component/frame limits reject overflow.
Arrays, including fixed-length annotations, currently describe managed backing
storage references; their element layout remains separately available in the
graph. Pointer ownership has no selected representation contract and is rejected
instead of being guessed from a scalar carrier. These are execution word ranges,
not a C struct ABI or artifact byte encoding.

This component is not yet called by ordinary product publication. It must replace
the storage layout owner when complete frame/root/call/host consumers are ready;
adding it as an unused production-side layout pass would increase startup work.
Structural and sanitizer tests cover recursive JSON, records, enums, optionals,
deep nesting, finite reference recursion, infinite value recursion, empty values,
component overflow and frame bounds. These layout-only tests do not establish
native field access, root scanning, product semantics or performance gain.

`component_frame.hpp` now consumes the same admitted graph's canonical one-based
type words to create value ranges. Zero type words preserve unused state holes
without allocating storage or permitting publication. A frame retains its exact
shape owner and shared ComponentReferenceOwner; that authority pins heap, Task
and callable validation context. Transfers compare the full authority, not just
arena numbers, because equal arena numbers do not prove callable identity.

Canonical components, transient transfer staging, initialization/destination
flags and depth-first traversal cursors share one word-storage allocation. The
staging range exists only for noncollecting publication/parallel copies; it is
not a second initialized boxed representation. Publication validates size,
discriminators, Boolean payloads and reference ownership before changing a
destination. Parallel transfers validate and stage every source before commit,
preserving overlapping phi semantics. Accepted frames are immovable, and
mutation/enumeration require the idle execution owner thread.

The frame's RootSource enumerator reads only initialized values and active
alternatives. It uses preallocated iterative traversal and synchronous individual
reference borrows, without reconstructing an aggregate into heap boxes. Union
discriminators use ordered alternative indices; enum discriminators retain their
exact signed source tags. Optional presence uses 0/1 and an inactive payload is
never inspected. Native scalar/reference words retain full 64-bit payloads.

Actual ValueStore collection tests establish string survival/reclamation through
nested record/union/optional frame roots. Task/callable authority and tag tests use
controlled validators; they do not establish scheduler or closure-graph tracing.
The raw component publication API is for trusted producers, not a foreign ABI
decoder. Every safepoint must include live frame RootSources, and borrowed root
descriptors must retire before their frames. Safepointing partial construction,
managed call/closure integration, artifact propagation, native emission and the
ordinary product switch remain incomplete. No performance gain is claimed.

### Managed construction and collection membership

`component_value_walk.hpp` now owns the common complete/partial traversal rules.
`ValueConstruction` retains a private component range and per-word initialization
bitmap. The shared scanner skips unwritten components and unselected/inactive
alternatives. Complete-value checks require every active scalar, reference and
discriminator; they do not require unused variant padding. Full int64/float64
payloads remain unchanged. Exact shape metadata is supplied to reference
validators, so a validator can distinguish array element types or callable
signatures instead of receiving only a broad reference category.

`ConstructionRoots` automatically registers a transaction after all constructor
allocations succeed. Intrusive registrations detach without allocation and can
be removed from the middle of the list. An optional base RootSource chain remains
a synchronous borrow whose owner must outlive the registry. Registry enumeration
and transaction mutation are serialized on the execution owner; exception guards
restore idle state. Destroying an active registration during enumeration or on
another thread violates the ownership contract and terminates; explicit mutation
operations reject those conditions without changing registered storage.

Construction paths use declared record fields or the already-selected alternative
ordinal. Component ranges are write-once. Discriminators must be selected before
descending into their payload and cannot be changed afterward. A complete child
may transfer only to a compatible shape within the exact same shape and collection
owners. Parent bytes and initialized bits publish before the child unregisters.
The child becomes committed and cannot mutate, commit or roll back again. Parent
rollback removes its temporary roots immediately; private component storage and
retained owners are released when the construction object is destroyed. Rollback
never recursively frees shared managed values. Newly unreachable managed
allocations become reclaimable through normal tracing.

Frame commit requires a `RegisteredComponentFrame` token. The token retains and
registers the destination frame with the exact same ConstructionRoots owner, so
commit cannot silently move the only reference into an unenumerated frame. A raw
ComponentFrame is not a commit target. Whole-value initialization publishes before
temporary roots detach. Completion now revalidates active references before
transfer; validators may fail or throw. The subsequent storage copy/publication
uses preallocated ranges without allocating. The earlier zero-revalidation rule
was superseded by the native publication validity review below. Execution must retain the activation token
through active and suspended frame lifetime. Transaction state is monotonic:
Active becomes Committed or Aborted. Failures leave it Active and preserve public
destinations, permitting repair or scope rollback.

Actual ValueStore tests cover collection between partial writes, missing fields,
child adoption, rollback after adoption, validator allocation failure, root-sink
exceptions, middle registration removal and publication into registered frames.
Compile-time gates prohibit raw-frame commit; runtime gates reject a token from
another collection owner. Construction-only native resource leases and host
capability attachment are not implemented by this managed-value component. Host
integration must establish their explicit rollback/transfer rules before use.
Ordinary source/artifact execution, native field operations and JSON codec switch
remain unqualified; these component tests are not performance acceptance.

| Product assessment | Disposition |
| --- | --- |
| Backend and automation benefit | Correct construction and rollback across JSON/record processing and collecting hosts |
| Agent verification and repair | One type traversal, explicit states and retained owners, reproducible partial-write/collection tests |
| Placement | Internal core runtime owner; no new VJ syntax, standard-library API or alternate execution selector |
| Complexity cost | Intrusive temporary/activation root registrations, bitmap storage and typed reference validation; product CPU/RSS effects remain unmeasured |

Storage is selected by shape, not a universal one-word aggregate handle:

- Scalars retain one machine word where appropriate.
- Fixed value records occupy a canonical component range when local or passed
  between managed functions; boxing is required only by lifetime/escape or an
  external carrier boundary.
- Variants retain a discriminator and their maximum payload range. A candidate
  JsonValue shape uses two words for its discriminator and scalar/reference
  payload, preserving full int64 and float64 values. Exact sizes are proposals
  until the layout implementation and tests establish them.
- Dynamic arrays own backing storage whose element stride follows the checked
  element shape. Inline JsonValue/JsonField elements avoid mandatory wrappers
  for every element. Root tracing follows element shapes and active tags.
- Heap references retain owner/generation protection. This design does not
  replace validation with unchecked native pointers.

Recursive layout analysis uses a shared type graph. Array backing storage and
explicit indirection break size recursion. Direct by-value layout cycles must
be diagnosed, not expanded indefinitely or assigned a traversal-dependent
layout. Audit currently legal recursive declarations before applying that
rule; source compatibility impact is an explicit acceptance item.

One canonical activation owns component storage and initialization state.
There is no parallel boxed frame or fallback selector. SSA values/locals have
shape plus component range. Generated code, interpreted execution and root
enumeration refer to those same ranges. Every successful operation publishes
all components before making a value initialized or allowing collection.

External host calls remain explicit boundaries. Tagged carriers are converted
and checked there against full shapes, not merely Handle. Source-language
operations on admitted values keep their layout proof through code generation.
Unsafe/foreign/stale values, dynamic bounds and real safepoints still require
runtime checks. Guards may be shared only within a proven noncollecting,
nonmutating lease; compiler metadata alone does not prove a handle live.

JSON parsing must construct this same general value storage. It must not use
a telemetry-specific decoder, special named record, separate JsonValue VM,
opaque document selector or reduced input validation. Native parser temporary
storage may be retired only after canonical values own all referenced bytes.

## Ownership, concurrency and failure invariants

1. Full transitive checking, including uncalled bodies, remains before effects.
2. Shape construction/admission is transactional. Artifact data records stable
   type/layout descriptions, never process-local addresses. Loading validates
   shapes and representation version before publication.
3. Frame ranges and borrowed heap views belong to the single execution owner.
   Suspension retains that exact state; shared cells and closure capture copy
   or retain values under their declared sharing contract.
4. GC scans initialized, live components and active variant alternatives.
   Allocation and collection are separate effects. Unknown foreign callbacks
   keep conservative collection/root publication behavior.
5. Noncollecting component copies cannot expose partially initialized values.
   Result failure preserves the public result contract and source diagnostics.
6. Mutation isolation remains semantic. Inline array/record storage must not
   expose a sibling value's mutation through a hidden shared backing store.
7. Parser failure, OOM, cancellation and code retirement release private
   allocations and native resources once. Code storage cannot outlive shapes
   or descriptor ownership. Background compilation reads immutable metadata;
   publication remains at an execution-owner safepoint.
8. Do not change full-width integers/floats, nullable behavior, error handling,
   duplicate fields or lifecycle behavior merely to fit a smaller carrier.

## Implementation and retirement order

### Concrete propagation and publication contract

The architecture audit requires these boundaries to be specified before code
changes. They are part of the replacement contract, not optional later gates.

**Shape authority and identity.** One admitted program owns `ProgramShapes`.
Its shape IDs are uint32 indices scoped by the program generation. Structural
nodes and nominal declaration identities come from the checked type graph;
nominal identity retains the authenticated module/declaration and generic
arguments. Aliases resolve under the selected language equivalence rules.
Equal byte layouts do not confer nominal equivalence or native capabilities.
Appending incremental source declarations publishes a new immutable snapshot
with stable existing IDs; executable ownership retains its exact snapshot.
Old executable owners never observe an in-place append to their tables.
Cross-generation IDs cannot be compared or dereferenced without validation.

**Representation boundary.** Add a versioned C++ typed-program view containing
the shape table, per-SSA/local/parameter/result shape IDs and checked operation
descriptors. ABI views are synchronous input borrows copied during admission.
Artifact representation version and shape graph are authenticated together;
loading checks IDs, sizes, alignment, ranges, recursive edges and reference maps
before publishing any executable body. Lazy-body admission must match the
declared signature shapes and the retained program snapshot. Interpreter,
baseline compiler, native/JIT and tier publication consume these same admitted
descriptors. Copying a function/catalog must copy/retain shape IDs and ownership,
never reduce an aggregate to ScalarHandle. This replaces the selected C++ scalar
view; it is not an additional runtime selector. Unselected external owners have
an explicit version boundary and are not evidence for the replaced product.

**Ranges and initialization.** A frame value is `(shapeId, componentOffset)`
with component count/alignment derived from its shape. Locals use the same rule.
The execution owner preallocates ranges before entry. Whole-value initialized
flags may be used only for a noncollecting staged commit. A component copy/phi
transfer first stages every source range, then writes every destination range,
then publishes initialization; this region cannot allocate, collect, suspend,
call foreign code or deliver source-level cancellation. Staging prevents
overlapping parallel-phi transfers from destroying an input. Initialization
cannot be published after only the first reference-bearing word.

**Safepointing construction.** Construction which may allocate/collect uses a
`ValueConstruction` transaction registered with the existing RootSource owner.
It is private result storage, not a second execution frame. Its selected
variant alternative and per-component initialization bitmap let root scanning
visit only already-written references. Unwritten bytes are never scanned.
Canonical parent frames, arguments, globals and existing children stay rooted.
After all components are valid, a noncollecting commit copies/publishes the
whole result and unregisters temporary roots. Failure unregisters and releases
private storage without changing the public destination. There is no assumption
that allocation, parser work or a host callback cannot trigger collection.

Nested construction transfers a completed child into parent-private storage in
a noncollecting commit. The parent publishes that component's initialized bit
before the child's temporary root registration is removed. Ownership of any
construction-only allocation lease transfers exactly once to the parent; the
child becomes committed and cannot roll it back. The parent's registration scans
transferred children until the parent commits or aborts. On abort, only leases
still owned by that parent are released, once; existing shared managed values
remain governed by tracing and are never recursively freed by rollback. A host
callback result follows the same transfer rule. Neither a child commit nor a
successful callback publishes a partially constructed parent to user code.

**Calls, returns and await.** Managed signatures specify ordered shape IDs and
component ranges. A call stages validated argument components while both caller
and callee storage are rooted; callee initialization is published before its
first safepoint. Results use a caller-owned result range committed only on
success. Pending results remain uninitialized. A suspended continuation retains
its frame, shapes and roots. Task outcomes own shape plus component storage;
fulfillment validates the expected completion shape and stages an atomic logical
commit into the awaiting frame. Cancellation/rejection never publishes partial
components and retires temporary/root/resource ownership exactly once.

**Closures, cells and globals.** Value captures own component copies described
by immutable capture shapes. Shared captures retain cell identity; each cell
owns shape plus component storage. Cell/global writes stage and commit complete
values on the execution owner. No foreign thread can directly read or mutate
that storage. Closure/cell/global roots use the same shape scanner as frames;
their retained references keep children live after caller locals disappear.

**Array construction and mutation.** Typed backing storage records element
shape, stride, length and capacity separately. Only committed elements below
length are scanned. A growing array transaction additionally roots a partially
constructed element via its component bitmap; unused capacity is not a root.
Value copies may share immutable backing. Write/append detaches or proves a
valid exclusive mutation lease before changing bytes, preserving snapshot and
sibling-value behavior. Tracing handles active variant tags inside inline
elements; it must not assume every payload word is a reference. Bounds, owner,
generation and shape checks remain at the appropriate dynamic boundary.

**JSON ownership.** The codec allocates through `ValueConstruction`, retaining
input and partial canonical containers as roots. The yyjson document is an
owned native temporary. All keys/strings must be copied into canonical owned
text, or have an explicitly retained native owner in the general value contract;
the first implementation selects copied owned text. No canonical value borrows
yyjson pointers. Successful root publication precedes document destruction.
Malformed input, conversion errors and OOM roll back the transaction and release
the document; failure cannot leak a partially initialized array/record/variant
into a frame. Native resource capabilities remain attached by authenticated
host construction, never inferred from nominal fields or equal layouts.

**Version and retirement gates.** The producer, artifact reader/writer, body
admission, frame/root owner and every selected compilation tier must pass the
typed descriptor contract before the product switches. Old representation
artifacts receive a clear version rejection when their reader is retired.
Remove replaced aggregate execution paths after representative gates pass;
do not claim success while a selected path still reconstructs scalar handles.

1. Implement and verify the canonical shape/layout owner, recursive size rules
   and reference maps independently of the old scalar-carrier restriction.
2. Retain complete shape identities in the C++ source producer and artifact
   boundary. Validate cross-function and phi compatibility against those shapes.
3. Replace canonical activation storage and aggregate operation semantics
   together, covering parameters, returns, locals, closures and suspension.
4. Lower typed component operations and managed calls directly in native code;
   expose eligible local aggregates to scalar replacement instead of opaque
   heap-helper calls.
5. Construct JSON and ordinary source aggregates in the same canonical storage.
   Remove replaced aggregate boxing/dispatch owners after their gates pass.

Do not leave a second production VM, permanent adapters, strategy names or
benchmark-only switches. Versioned external boundaries are explicit migration
contracts, not an excuse to keep replaced product execution alive. No Rust
implementation changes are part of this C++ replacement.

## Acceptance

Structural gates: full-width scalar variant payloads, reordered fields, generic
instantiation, recursive arrays/enums, direct size-cycle diagnostics, shape
identity after artifact reload, initialized-range publication and precise roots.
Behavioral gates: copied-value mutation isolation, host ingress rejection,
foreign/stale handles, GC at nested calls, closures/shared cells, suspension,
cancellation, parser failures and native resource retirement.

Product gates: unchanged telemetry input/output/error contract on ordinary
source and artifact paths, the accepted database workload requalified, and
representative automation tasks. Performance gates: fresh reproducible builds,
capacity-qualified repeated Node controls, source/artifact startup, first valid
request, CPU, p95, throughput and memory independently. Record compiler/layout
preparation costs and retained shape/code memory. No expected overall gain is
known yet; measured failure to improve must revise the design rather than add
special cases.

Backend benefit: ordinary structured data and managed calls use checked layouts
without mandatory opaque boxing at every operation. Agent benefit: explicit
shape, root, effect and ingress contracts make repairs verifiable. Placement:
compiler, execution ABI and general runtime storage, with codecs consuming that
shared boundary. It is not a new benchmark API or a promise of Node parity.

## Product integration authority audit

Date: 2026-10-09. This section records verified source boundaries and the next
implementation contract. It does not announce a product switch or a performance
gain. No Rust implementation is changed.

### Source observations

- `admit_program_functions` explicitly returns numeric CFG admission, not an
  executable publication capability. It checks every materialized body, shape,
  storage, host signature and complete type transfer before publishing facts.
- `validate_host_nominal_shapes` states that field schemas cannot authenticate
  nominal declarations or artifact producers. Database, transaction and key
  schemas have an integer token; route-index has an integer route count.
- `checked_graph_matches_host_type` compares nominal types through supplied
  anchors. `validate_host_signature_metadata` requires those anchors to have
  been authenticated by its caller; it does not authenticate the map itself.
- `CheckedProgramSession::prepare` prepares session types and aggregate layouts,
  prepares host services, binds literals and prepares the execution bootstrap,
  then commits and publishes. Numeric admission alone is not this transaction.
- Database capability lookup uses `ValueStore::native_resource` with an exact
  host kind and then a concrete `DatabaseResource` or
  `DatabaseTransactionResource` cast. Copies of public fields grant neither
  capability. Accepted work retains leases independently of admission close.
- The ordinary source submission path already resolves host nominal types
  through completely checked standard-module declarations. It checks each
  declaration belongs to the checked compilation graph, rejects conflicting
  declarations, captures origins, authenticates session nominal tokens, and
  checks each host anchor against the captured declaration before preparing
  host services (`CheckedSourceSubmission::prepare`, lines 209–276 at audit).
  Reuse that owner rather than resolving nominal names again during execution.
- `CheckedProgramArtifact::decode` checks format/limits, exact executable
  producer compatibility and content integrity, then calls numeric
  `publish_tables`. Its source explicitly states integrity is not provenance.
  Explicit executable artifacts and authenticated automatic source-cache
  entries are different contracts; this audit does not impose a signing scheme
  or assert that an explicit artifact must be treated as untrusted input.
- `CheckedComponentProgram::freeze` currently consumes numeric admission and
  retains its source generation. Its scalar fixture validates body/frame/call
  binding. It neither authenticates host anchors nor publishes host services.
  Its general struct layouts therefore cannot be used as the resource policy.

These observations prevent using the new metadata owner as a replacement for
host publication. They do not demonstrate a current authority bypass or explain
an exclusive fraction of the fivefold CPU gap.

### Selected replacement boundary

The representation owner must distinguish data records from opaque resources
using a compiler/stdlib-authenticated binding from the owning source or artifact
admission transaction. The binding retains the exact checked graph, declaration
identity and program generation, selected host identity, and resource policy.
Caller-supplied names, token fields, shape equality and host-ID maps are not
native-resource publication capabilities. Do not add a separate nominal
discovery pass. Representation classification and native-resource authority are
separate: an admitted schema/map may describe a required resource kind without
creating a capability. Runtime construction and use must still validate the
actual resource owner and concrete capability. The source and explicit artifact
paths must each retain their stated admission/trust contracts; do not introduce
a new provenance or signature requirement merely to choose storage layout.

Data records use component fields. Opaque resources use one retained managed
resource identity and expose declared observations through typed operations;
public metadata is not a shadow carrier for authority. Resource copies share
identity. Field update and ordinary record construction cannot produce or alter
a capability. Source compatibility for historical token/count fields must be
resolved at semantic checking before rollout, with all affected stdlib callers
migrated to the selected public contract. Do not preserve the old representation
through an automatic boxing bridge.

Host result construction retains a private resource owner until a complete
value has been published into a registered frame or Task result. Rejection and
cancellation abandon unpublished construction without losing cleanup ownership.
Native use obtains a scoped accepted-work lease before suspension; closing
admission does not invalidate a lease already accepted. Resource operations
validate execution owner, stale generation, checked resource identity and
concrete native capability. Root tracing preserves the resource while a frame,
Task, closure or accepted-work owner still retains it. Physical release follows
that ownership contract and any required asynchronous cleanup receipt.

### Implementation order and acceptance

1. Trace and expose the existing source and artifact authentication owners at
   session publication. A new binding capability must be issued there, not by
   numeric `publish_tables` or a public host-map constructor. Verify independent
   source/artifact producer paths rather than assuming equal trust.
2. Select resource representation from that capability while freezing layout
   metadata. Reuse admitted per-value facts; avoid a second graph/type authority.
3. Implement typed resource construction, borrowing and root publication using
   the same lifetime owner as data construction and Task settlement. Replace
   field-based resource operations in affected source/stdlib contracts.
4. Integrate component storage, direct/indirect managed calls, closures, async
   calls, host operations and typed heap/JSON construction into ordinary product
   publication. No successful fixture alone permits retiring a production owner.
5. Validate wrong owner/generation/kind/concrete capability, forged source
   construction, pending-work close/cancel, publication rollback, collection
   while suspended and exactly owned cleanup. Requalify ordinary source and
   artifact applications including database and telemetry, with alternating
   controls and client-capacity qualification before publishing new ratios.

Benefit: one correct resource/lifetime boundary for backend and automation
applications; explicit admission states improve agent diagnosis and repair.
Placement: compiler-authenticated representation and runtime ownership belong
in the execution core; public resource behavior remains in stdlib. Cost: resource
policy metadata, scoped leases, semantic migration and cross-owner tests. Expected
whole-application speedup remains unknown until equivalent product measurements.

## Opaque resource representation implementation

The compiler-owned host type schema now explicitly marks native-resource
nominals (database, transaction, signing/verification key and route index).
This flag defines required storage policy; it does not attach a capability.
`CheckedComponentProgram` derives resource shape requirements from the admitted
host map, preserving graph identity rather than recognizing names or token
fields. This map classifies representation only, as distinct from source/artifact
trust and host capability publication described above.

`CheckedValueLayouts` resolves each requirement to its canonical graph shape,
rejects unknown/data host kinds, missing nominal metadata, non-record/variant or
generic targets, and conflicting kinds for the same shape. Equivalent nodes
share the policy. Independent nominal records keep inline data representation.
A resource occupies one reference word with its required native kind retained
in the descriptor; its public fields do not become component ranges. Recursive
scanning, private construction, frame publication and transfers consume the same
reference policy. Construction cannot descend through a resource to fabricate a
token field. Complete value publication still invokes the execution-owned exact
shape/reference validator; it must check actual native kind and concrete
capability as well as execution owner, layout and generation.

This does not change ordinary product storage, introduce a resource adapter,
or qualify real DB/crypto close/cancel behavior. The controlled ValueStore
capability fixture exercises existing native-record handles as input to the
replacement component contract. It is not the selected future typed-heap ABI.
Full typed-heap resource construction, public field semantics, async accepted-work
settlement and ordinary product integration remain outstanding. No whole-product
performance gain is inferred from resource layout support.

Component validation is retained under
`../plan/evidence/component-resource-1791525829912465000/`: seven focused targets,
seventeen successful configure/build/CTest and warning-as-error ASan/UBSan
compile/run commands, fourteen binary identities and unchanged primary source
pins. C++ and general reviews found no actionable issues. This fixture receipt
explicitly excludes complete input closure authentication, ordinary product
execution and performance acceptance. Its superseded predecessor remains
archived. Both unique generated directories were released after verified source
compression and product inventory; 101,870,103 generated bytes were retired.

## Typed heap implementation contract

The next heap owner stores strings/bytes, immutable arrays of complete component
ranges, and native resources directly. It does not wrap array scalar/variant
members in separate heap entries or retain a second ValueStore representation.
It retains one immutable layout graph and uses the existing process-wide arena
identity registry; reusing that identity allocator does not adapt old value
storage. Handles carry owner, slot and generation. Exhausted generations retire
the slot permanently rather than wrapping and revalidating stale values.

Array count is explicit, including zero-word elements. Size/stride arithmetic
and fixed-length contracts are checked before allocation. Creation stages and
validates every complete element before publishing one immutable array entry.
Reads require the referenced entry to remain rooted, and borrow canonical ranges
only until the next heap mutation/collection.
Source mutation operations must publish a new isolated version; no mutable
backing borrow is exposed by this first heap owner. Array update algorithms and
construction registrations spanning parser safepoints remain integration work.

Resource entries retain actual capabilities directly, without token/count record
wrappers. A retained native policy validates kind and concrete capability during
trusted host construction and scoped borrow. Metadata flags grant no authority.
Scalar/variant values and data records live in frames or array component ranges;
this owner allocates entries only for reference-bearing storage boundaries.

Collection traces frame/construction roots and typed array elements through the
shared component walker, scanning only active alternatives. It builds all marks
and reserves retirement storage before sweeping; bad roots, failed enumeration,
or allocation failure leave all live entries intact. The owner is execution-thread
bound and rejects mutation/collection reentry. Native destruction runs during the
nonreentrant sweep and cannot execute source effects or mutate execution root
registrations. The future execution safepoint owner must enforce that complete
root-publication exclusion; this standalone heap does not freeze foreign roots. Strings validate UTF-8 once
at creation; bytes retain arbitrary octets. New production string/JSON behavior
still requires differential contract gates, not only constructor fixtures.

The initial heap rejects Task/function edges and foreign root namespaces explicitly.
It must not sweep until the future joint Task/closure/heap tracing protocol proves
complete reachability. Ordinary product switching therefore remains gated on that
protocol, versioned execution integration and equivalent application acceptance.
Expected benefit is fewer mandatory scalar/variant entries and direct typed element
access; whole-product CPU/RSS benefit remains unknown until measured.

## Confirmed root mechanism in ordinary JSON execution

The ordinary product's `JsonValueHost::parse` calls yyjson and then recursively
calls `decode`. `decode` ends every non-null node with `make_variant`; null also
allocates a variant. Object members additionally allocate key strings and
`JsonField` records before publishing the object array. These are required by
the selected one-word Handle carrier and boxed ValueStore representation, not
by the JSON workload itself. The source owner retains exact checked type facts,
but the scalar execution interface cannot hold the discriminator plus a
full-width payload inline. Native compilation therefore still invokes opaque
heap/tag/field helpers instead of consuming typed fields directly.

This establishes a representation-induced allocation mechanism. From the actual
constructor calls, `[1,2,3]` requires five logical heap entries (three scalar
variants, one array, one outer variant); `{"a":1}` requires five (key, scalar
variant, field record, field array and outer variant). Complete component storage
can represent the same array with one reference entry plus an inline outer value,
and the object with a key string plus a field-array entry and inline outer value.
These are source-derived entry counts, not malloc counts, benchmark results,
accepted JSON equivalence or predicted speedup. Parser scratch and backing-storage
allocations are separate. Published telemetry already diagnosed 343 variants and
251 records among 1,115 logical allocations per 32-event response.

The replacement therefore changes the common representation and execution
boundary, then makes JSON construct that representation. It must not merely swap
the native implementation language, tweak the load generator, remove workload
validation, or optimize an isolated JSON helper while preserving boxed values
through every managed call. Component storage is a prerequisite; root repair is
complete only when the ordinary parser/JSON/managed/native paths use it and old
boxing owners are retired after semantic and representative-workload gates.

The sampled JSON category is 24.9% of observations, and boundary/execution costs
are separate. This evidence does not establish that boxing or JSON alone causes
all of the 5.14x/5.29x CPU ratios. Whole-gap exclusive attribution remains open;
measurements after the product replacement must verify the causal prediction.

Typed heap fixture receipt:
`../plan/evidence/component-heap-1791526572757016000/`. Four CMake/CTest targets
and the standalone heap warning-as-error ASan/UBSan compile/run passed; five
commands and five product identities, unchanged primary source pins, partial
input provenance. C++ and general review found no actionable issues. The prior
successful fixture generation remains archived. Both experiment products were
released after verified compression and identity inventory: 20,948,563 generated
bytes retired. No ordinary product or JSON differential benchmark was run.

## JSON codec replacement boundary

The replacement codec consumes compiler-selected canonical JsonValue/JsonField
anchors and the same ComponentHeap/reference authority as its destination
construction. Binding validates the complete recursive schema, arbitrary enum
tags, field order, and canonical layouts once. It is not a telemetry decoder or
an old-value conversion adapter. Parsing uses the existing yyjson NOFLAG grammar
and numeric rules, then writes tags/full-width payloads directly into general
component arrays. Object field records are inline ranges in their array. Only
strings and array backing entries require heap identities.

Input and result are synchronous owner-thread borrows. Parse and stringify are
noncollecting host operations with no user callbacks or safepoints during private
materialization; final publication invokes the retained trusted noncollecting
reference validator. The heap already uses explicit collection. Publication writes
one complete result into its registered construction before returning. Invalid
JSON still produces the Null alternative; native allocation, container/depth,
owner and schema failures reject without changing the destination. Partial heap
entries become garbage for the next explicit collection, not leaked ownership.
The future host effect contract must preserve noncollection through this native
call or provide parser-spanning construction registrations before allowing new
safepoints. Do not assume allocation means collection is safe in the middle.

Serialization reads the canonical values, preserving object order/duplicates,
full int64 values, finite floating formatting, embedded NUL and Unicode escaping.
It checks tags, scalar payloads and exact backing-array types; failed serialization
preserves the caller's previous output. Heap String entries already guarantee
UTF-8, so quoting does not repeat validity scans. Parser temporary document bytes
are freed only after owned strings/backings have been constructed.

Differential component tests must compare the same corpus and error behavior
against the current codec, including reordered tags/fields, invalid inputs,
512/513 nesting, stale/foreign references and allocation failure. Root retention
must be exercised from private construction through managed-frame publication.
No codec test constitutes product switching or Node performance acceptance.

The ordinary-product cutover owner is `CheckedProgramSession::prepare`: it still
publishes VjCppScalarCfgProgramView and scalar body views at bootstrap. Native
ContinuationBorrow still exposes one uint64 slot per SSA/local/cell. Swapping only
the JSON host implementation would therefore require reboxing or a parallel value
representation. Neither is selected. The next execution owner must consume frozen
component ranges and typed host result construction at this publication boundary,
including managed calls, Task settlement, closures and root safepoints; only then
can the ordinary boxed JSON owner be removed. No unused new metadata pass is added
to the current product startup.

JSON differential fixture receipt:
`../plan/evidence/component-json-1791527626664475000/`. Six successful commands
cover vendored-parser ASan/UBSan compilation, warning-as-error codec/oracle compile
and run, and four-target CMake/CTest. Primary pins remain unchanged; complete input
closure is not authenticated. C++ and general reviews found no actionable issues.
C++ allocation injection does not exercise yyjson allocator failure. One-entry
array construction is a representation invariant test, not a performance result.
Both the final and preceding successful fixture generations were compressed and
verified before retiring 49,489,772 generated bytes. Ordinary product execution,
Node equivalence/performance and total root-cause repair remain incomplete.

## Component activation execution boundary

The replacement activation executes retained admitted numeric bodies against the
same ComponentFrame used by calls, construction and root tracing. It introduces
no boxed shadow slots or public strategy selector. Block indices, incoming phi
maps and shared-local requirements are frozen once with the program. Phi inputs
move in one staged parallel transfer; plain local loads/stores move complete
ranges. Wrapping uint64 integer arithmetic and signed comparisons preserve the
current integer contract. Exact type transfers already unify local/phi identities;
the activation does not infer types again.

At host/literal/aggregate/global/closure/shared-cell/resume instructions, the
activation returns an explicit typed boundary retaining its program generation,
registered frame, instruction and argument IDs. It stops before executing the
operation. Successful completion publishes a complete construction into the
exact result range before advancing the cursor; void/effect-only operations
publish no result. Native failure faults the activation. Managed completion must
present the returned call issued for this activation's exact frozen site and
unique dynamic invocation. The activation issues the call itself, stamps private
activation identity and a monotonic epoch, and consumes that epoch on completion.
Retaining a prior returned call cannot acknowledge a later loop iteration; epoch
exhaustion rejects before setup. A
suspension boundary retains state; its future Task-settlement capability/API is
not implemented by this activation, so no unauthenticated resume is exposed;
Return retains the complete result until its caller/result owner publishes it.

Captured shared locals cannot use ordinary local ranges as shadow cell values.
Their loads/stores return to the owning shared-cell boundary; cell construction,
closure captures and joint tracing remain execution-session integration gates.
String literals likewise require the heap/literal owner before cursor advancement.
Host/native completion cannot simply acknowledge a single-word result.

Instruction quanta provide a cooperative yield with no Task settlement or source
suspension. Cursors advance only after a completed operation; pending boundaries
reject a second advance. Wrong-thread, retired-frame, shape, uninitialized-value
and incomplete-publication failures do not resume execution. The ordinary product
bootstrap/native tier must adopt this range/cursor contract after all native,
shared-state, closure, Task and lifecycle owners pass representative gates.

Each registered frame permits only one activation creation. Duplicate cursors
cannot restart a partially executed body after its original cursor is destroyed.
Block and direct-call indices use frozen dense tables; loop/call execution does
not build lookup maps or scan the call catalogue. Public boundary rejection faults
the activation; the execution session still owns resource cleanup and cancellation.

Cross-function admission previously collected FunctionId definitions while checking
calls in serialized block order. A dominating entry definition could appear after
a loop block in that storage order and be incorrectly rejected. Admission now
collects the complete definition catalogue before checking calls. Structural/SSA
bounds, uniqueness and dominance remain independently required; block serialization
does not establish execution order.

Activation fixture receipt:
`../plan/evidence/component-activation-1791530265165055000/`. Five successful
commands cover warning-as-error ASan/UBSan compilation/execution, CMake configure,
six-target build and CTest. All six tests pass, including full-width record
calls/locals, reordered blocks, parallel phis, cooperative yields, construction
publication, terminal/duplicate cursor rejection, and three calls at one static
site that reject stale returned invocation proofs. Primary pins remain unchanged;
complete input closure is not authenticated. C++ and general reviews approve this
component scope. Unsupported callable-root collection fails without sweeping;
it does not demonstrate joint tracing. The preceding failure preserves the
admission-order regression, and the first fixture failure preserves invalid
FunctionId metadata. All four terminal generations were compressed and verified
before retiring 55,092,100 generated bytes. This is correctness evidence for a
replacement component, not ordinary product cutover or performance acceptance.

## Aggregate execution owner (implementation gate)

The next session boundary owner binds the exact retained component program,
heap, reference authority and construction registry. It consumes pending admitted
record/array primitives and literal instructions directly from their rooted frame.
Record construction, field read/write and copy use inline checked ranges; array
read/length/copy use immutable typed backing storage. Array writes and append
stage a replacement backing before publishing its handle. No operand passes
through VjValue boxed records/variants or the old aggregate layout registry.

[Swift Array's implementation](https://github.com/swiftlang/swift/blob/main/stdlib/public/core/Array.swift)
separates independent value semantics from shared backing and uses copy-on-write
for mutations. VJ adopts that semantic separation, with initially immutable
backings and replacement on every write. Unique-owner in-place mutation is not
safe without an execution-wide alias proof and is not added in this stage.
This has O(n) array writes/append and is not a claimed final growth strategy.
[Rust ownership documentation](https://doc.rust-lang.org/book/ch04-01-what-is-ownership.html)
reinforces keeping borrowing and lifetime ownership explicit; VJ retains rooted
source frames and forbids collection or callbacks while consuming borrowed views.
No Rust borrowing API or source-language ownership change is implied.

The complete operation stages its result privately, writes one construction and
then acknowledges the pending activation. Bounds, exact kinds/shape/owner,
negative indices, fixed array length and component capacity reject before
publication. Failure leaves the destination and activation cursor unchanged;
the session must either retry an allocation failure or explicitly reject/cancel.
New unreachable backing storage is reclaimed by tracing. Native/reference fields
retain their existing capabilities; immutable sharing does not clone capabilities.
This core language owner benefits general backend/automation aggregates without
adding source APIs, packages or platform behavior. It remains a component until
host, Task, closure and joint tracing contracts permit ordinary product cutover.

The aggregate boundary is now implemented as ComponentAggregateExecutor. It
checks exact activation/program/heap/reference/collection-registry identities
before executing an admitted primitive. Literal materialization and all record
and array operation branches consume rooted component operands directly; complete
construction publication acknowledges the same pending cursor. Array copies share
immutable storage, while write/append create replacement storage. Borrowed aggregate
results remain subject to the existing admitted receiver-scope escape rules.

Evidence: `../plan/evidence/component-aggregate-1791530777828067000/`. Five
commands pass: warning-as-error ASan/UBSan compile/run, CMake configure, six-target
build and six-test CTest. Coverage includes all record/array operation branches,
full-width record elements, independent copies after mutation, literal/record to
managed-call publication, scalar and zero-stride arrays, fixed-length positive
paths, wrong registry and negative-index rejection without cursor advancement.
The existing heap gate retains fixed-length and capacity rejection coverage;
new executor-specific allocation fault injection and full operation differential
coverage remain unqualified. Primary pins are unchanged; complete input closure
is not authenticated. C++ and general reviews approve this component scope.

Two retained failed generations contain fixture errors caught by unchanged
admission: undefined SSA slots on the fixed-array path and a borrowed record
escaping through return. They were corrected by exact slot counts and a separate
ordinary read for return. Four terminal acquisitions were compressed and verified
before retiring 56,708,973 generated bytes; source/logs/failures and product identity
inventories remain. No ordinary bootstrap, host catalogue, closure/Task/joint
tracer or performance acceptance is inferred. Temporary output/argument vectors
and O(n) replacement writes remain explicit implementation costs, not final
performance architecture claims.

## Tagged and optional intrinsic boundary

Compiler-owned Variant/Optional helper identities must execute against the same
canonical component storage as records and arrays. They are internal operations,
not a new host ABI or source API. Exact result/argument type words select their
layouts; the old boxed layout registry and optional scalar boxes do not participate.
Named variant tags retain their signed values. Nullable has absent/present tags
0/1; two-alternative nullable unions retain their actual Null/child indices.
Canonical standalone Null has zero components. Inactive padding is not a payload.

[Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html) retains explicit
types and projections into typed places. The mechanism adopted here is carrying
that type/layout information through discriminant and payload operations rather
than recovering it from an opaque heap handle. This is a VJ design inference,
not reuse of Rust's ABI or niche optimization. Full-width components trade more
frame space for eliminating general scalar/tag boxes and hidden heap indirection.
No niche encoding is selected without a complete checked layout/ownership proof.

Construction and copy stage complete tagged ranges; tag/is/has-value produce
scalars, and payload/unwrap read only the active range. Wrong-alternative payload
and absent unwrap leave the cursor/result unchanged. Sources stay registered
through publication; these operations do not allocate managed heap entries or
collect. Existing exact-type and primitive admission remains authoritative.
General host calls remain separate effects. Acceptance requires actual admitted
CFG operation coverage, signed/nonsequential tags, multiword/zero-word payloads,
nullable reference and scalar states, failures, and transitive retention. Any
allocation-fault, broader differential or product coverage not run stays unknown.

Tagged/optional intrinsics now run in the same ComponentAggregateExecutor as
record/array operations. The actual admitted instruction and exact source/result
layout determine tag and payload ranges. All five Variant and four Optional
operations are covered, including standalone zero-component Null. No ValueStore
variant or optional wrapper is created. Temporary native vectors/constructions
still allocate; this is not allocation-free execution or a throughput claim.

The initial fixture exposed an owning type-transfer defect: unused Variant Tag,
Variant Is and Optional HasValue results lacked primitive constraints and could
remain unresolved without caller hints. Checked exact transfer now adds Integer,
Boolean and Boolean constraints respectively to its existing solver. Contextual
identity, ambiguity handling and conflict checks remain unchanged. Valid fixtures
supply no hints for these helper results. Three contradictory result-root fixtures
verify rejection by full program admission, not which individual check rejects.

Evidence: `../plan/evidence/component-tagged-1791531331602480000/`. Five successful
commands cover warning-as-error ASan/UBSan compile/run, CMake configure, six-target
build and six-test CTest. Nine admitted execution cases combine Nullable and both
Null-union orders with normal return, wrong-alternative projection, and absent
unwrap. Signed/nonsequential enum tags, full-width scalar/record/string and void
alternatives, reference retention and pending failure publication are checked.
The one-entry heap remains occupied by the rooted String throughout: intrinsic
operations require no additional managed wrapper entries. This is a representation
invariant test, not a benchmark or a claim about native allocations.

C++ and general reviews approve this scope. Primary source pins remain unchanged;
complete input closure, intrinsic allocation-fault injection, wider differential
corpora, Task/closure/joint tracing and ordinary product cutover remain unqualified.
The failed missing-constraint acquisition and successful precursor are retained.
Three terminal generations were compressed and source/product hashes verified
before releasing 47,409,853 generated bytes. Ordinary product performance and the
mainstream-language goal remain unproven.

## Typed JSON host dispatch boundary

A single component host owner will bind compiler-owned typed JSON operations from
the retained admitted program. Binding freezes exact signature/result/argument
words and selects JsonValue/JsonField using the source owner's nominal map, not
names discovered in a runtime value. Schema checks validate layout but do not
create nominal or artifact authority. ParseValue, StringifyValue and IsValid are
the initial admitted handlers; unimplemented general hosts must reject explicitly.
This is the replacement host dispatch owner, not a JSON-only product selector or
an adapter to the old boxed ABI.

The pending activation's exact program, registered collection owner and reference
authority must match before reading operands. Each String/JsonValue operand stays
rooted throughout a noncollecting, callback-free native operation. Parse publishes
into registered ValueConstruction; stringify stages owned output then publishes
one checked String; IsValid produces Bool. Cursor acknowledgement occurs only
following complete typed publication. Invalid JSON follows the codec's existing
Null result contract; capacity/schema/owner/native allocation failure preserves
the receiver and pending cursor. Unreachable partial output is reclaimed later.

The [V8 embedding guide](https://v8.dev/docs/embed) separates managed value lifetime
from the native code that temporarily accesses it through scoped handles. The
applicable principle here is an explicit rooted scope spanning native work and
publication. VJ uses retained typed frames/constructions rather than V8 handles;
no promise of collection inside parser traversal is introduced. The same codec
must serve normal host execution, with no request-specific prepared path.

Acceptance must bind real compiler identities/signatures and execute admitted
literal -> parse -> stringify -> validation instructions; include recursive objects,
invalid input, collection between completed calls, owner/signature negatives and
failure atomicity. This core/stdlib boundary benefits general backend JSON use and
adds no source API. Ordinary bootstrap, indirect hosts, all other host operations,
Task/closure/joint tracing and product/Node performance remain separate gates.

ComponentHostExecutor now binds the three typed JSON handlers from the retained
admitted source signatures. The same ComponentJson implementation serves actual
pending host instructions. No separate workload parser, boxed conversion or new
product selector was introduced. String and array entries have immutable backing
at stable unique_ptr<Entry> addresses: rooted views survive publication of other
entries, while collection/destruction ends borrowing. This makes parse input
borrowing explicit without adding a full input copy to every host call.

Evidence: `../plan/evidence/component-host-1791531900328788000/`. Six successful
commands cover vendored yyjson ASan/UBSan compilation, warning-as-error host/codec
compile and run, CMake configure, seven-target build and seven-test CTest. Nine
product identities and unchanged primary source pins are retained. The recipe's
initial target enumeration omitted the first CMake target; its terminal bytes were
still present and were authenticated before archival/cleanup. Complete input
closure remains unauthenticated.

The admitted literal -> ParseValue -> StringifyValue -> IsValid pipeline preserves
recursive objects, duplicate/order, signed int64 and NUL strings; malformed input
returns the selected Null alternative and IsValid=false. Collection between calls
retains operands/results. Signature, missing-anchor and module negatives fail
admission; foreign collection registry/arena fails execution binding or dispatch.
Parse capacity failure leaves input and pending receiver unchanged, then collection
reclaims partial output. Stringify output capacity failure likewise leaves its
receiver unwritten. IsValid-only binding requires no JsonValue/JsonField anchors.
C++ and general reviews approve this component scope, without independently
executing or verifying the acquisition.

Two successful terminal fixture generations were archived and byte/hash verified
before releasing 65,311,029 generated bytes. Broader corpus/OOM differential,
indirect host identities, all remaining hosts, closure/Task/shared-cell/joint
tracing and ordinary bootstrap integration remain gates. There is no new product
benchmark, speed claim or performance acceptance from this component pipeline.

## Module global state boundary

Each replacement execution session needs one registered global component frame,
frozen from the admitted global type words. Module initializers and ordinary
functions read/write this same owner; there is no per-activation global shadow or
single-word backing. Uninitialized reads fail before result publication. Stores
stage an exact complete range and commit without allocation or reference callbacks;
loads publish a complete registered construction. The global registration survives
initializer/caller retirement and is released with the session. GC traces only
initialized slots through the existing component walker.

A pending effect-only instruction must hold the activation's busy guard while its
owning callback commits, then acknowledge the cursor without another fallible
step. A failed callback keeps the instruction pending. Re-entry/collection within
a global store is not allowed; the transfer path runs no callbacks or allocation.
This closes the publication/acknowledgement boundary for state-changing internal
operations. It is not an atomic database transaction or an authorization mechanism
for external effects. Thread, exact program/root/reference ownership, type and
initialization remain required before touching state.

The applicable mature typed-place principle remains the documented Rust MIR
comparison: global storage has one exact type/representation rather than an opaque
carrier reinterpreted at every access. This core owner supports backend module
state without new source APIs. Ordered module initialization, Task/closure/global
sharing policy, joint root tracing, ordinary bootstrap and product performance
still require session integration. Acceptance includes initializer-to-caller
publication, multiword reference values surviving initializer retirement, failed
uninitialized load/store, exact owner mismatch and non-reentrant effect completion.

ComponentGlobalState now owns the registered global frame. ConstructionRoots grants
one non-owning global-state lease per execution domain: duplicate creation rejects,
failed creation never claims the lease, and destruction releases it before token
teardown. Global data remains registered until state retirement. Scalars stored in
legacy ABI initial_value metadata are explicitly rejected; normal checked source
lowering starts globals uninitialized and emits typed initializer functions. A new
canonical initial-image owner is required before accepting other initial state.
No scalar-to-component initialization adapter is introduced.

ComponentActivation::complete_effect checks an effect-only pending boundary and
holds its busy guard across the owning commit callback. The global store uses the
existing staged full-range transfer, with no allocation or reference callbacks
between commit and cursor acknowledgement. Failed effects remain pending; this
callback contract does not claim rollback for arbitrary external effects.

Evidence: `../plan/evidence/component-globals-1791532483283778000/`. Five commands
pass warning-as-error ASan/UBSan compile/run, CMake configure, eight-target build
and eight-test CTest. Gates execute admitted initializer/store/load instructions
for full-width record/String globals; test uninitialized read and store rejection,
rejected/reentrant effect completion, foreign registry and duplicate/recreated
owners, global-only retention after initializer/caller retirement, and reclaim
after global retirement. Primary pins are unchanged and nine product identities
are retained; complete input closure is not authenticated. C++ and general reviews
approve this component scope, without independently verifying the acquisition.

The first failed fixture used a noncanonical Void-return value; its source and
abort diagnostic remain retained. No admission check was relaxed. Both terminal
acquisitions were compressed and byte/hash checked before releasing 30,613,162
generated bytes. Initialized-image metadata, allocation-fault injection, ordered
initializer scheduling, global revisions, closure/Task/shared-cell/joint tracing,
ordinary bootstrap and product performance remain incomplete. No new benchmark or
Node parity claim follows from component state acceptance.

## Replacement execution session

A component execution session must become the single owner of the retained admitted
program, heap/reference authority, construction registry, canonical globals and
native dispatch. One iterative activation stack drives ordinary direct calls and
complete returns, including module initializers in their retained admitted order.
No native C++ recursion, boxed argument vector or second execution selector is
introduced. Direct function values validate against the same program catalogue;
closure/Task references remain rejected until their owners are implemented.

The first run publishes every initializer before entry. Initializers run once per
session, while subsequent entry calls share globals. A failed initializer or body
faults the session; failed work cannot silently restart. Any native allocation
exception unwinds pending calls deepest-first and retires temporary frame roots.
A returned result retains its registered typed frame and heap; it never returns
an unrooted borrowed component span. The caller must retain that result while
accessing its components/references. Global state remains session-owned and is
released with the session.

Synchronous calls, implemented native/aggregate/global operations and cooperative
yields run through one driver. Unknown instructions, indirect callables, shared
cells, closures, suspension and async spawn must fail explicitly. There is no
ordinary product cutover until those complete contracts are implemented. Collection
still cannot traverse function/Task roots; the session must not expose an unsafe
partial collector as a product GC. This is the core owner for eventual bootstrap,
not a separate source API or benchmark path. Acceptance must cover ordered globals,
nested complete-value calls, typed JSON host dispatch, repeated entry without
reinitialization, fault persistence, cleanup and result lifetime.

ComponentExecutionSession now drives the implemented boundaries itself. The session
retains one heap/reference/root/global/native domain and performs direct managed
calls through an iterative stack. Each stack item owns its incoming call and
activation; explicit child-first teardown also runs during exceptions. Closure
code classification is frozen from admitted MakeClosure targets, matching capture
admission, and direct function references require exact catalogue/signature identity.
Async entry rejects before any initializer effects. Return retains its registered
frame and a read-only heap view rather than exposing a partial collection API.

Evidence: `../plan/evidence/component-session-1791533364376839000/`. Six commands
pass: vendored yyjson sanitizer build, warning-as-error ASan/UBSan session compile
and run, CMake configure, nine-target build and nine-test CTest. Eleven product
identities and unchanged primary pins remain; complete input closure is not
authenticated. The shared JSON fixture was extracted without changing its contract.
C++ and general reviews approve this scope without independently verifying the
acquisition.

Gates cover dependent ordered initializers, repeated entry sharing incremented
global state, 2,000-deep direct calls without native recursion, typed JSON host
pipelines, multiword JsonValue crossing managed return and session destruction,
nested capacity failure and persistent session fault, plus six C++ allocation
failure countdowns during execution. Countdown failures demonstrate unwind at
those points, not exhaustive OOM or precisely isolated stack-growth coverage.
A failed expansion fixture omitted its Bool graph node; the fixture was corrected
without changing semantic admission, and the failed source/diagnostic is retained.

Three terminal generations were compressed and byte/hash verified before releasing
94,433,918 generated bytes. The session still has no joint collection boundary:
allocation-heavy sustained runs are not product-ready. Task/closure/shared-cell/
indirect and remaining native owners, revisions/cancellation, ordinary bootstrap,
startup and Node performance acceptance remain incomplete. No old fallback was
introduced and no component workload is used to claim product parity.

## Session collection boundary

Collection must freeze the construction registry from root enumeration through
sweep, not only while copying roots. Registered frames must reject publication
and transfer throughout that lease; root enumeration gets read-only permission
while the registry enumerates. Construction/call/global mutation and registration
retirement remain unavailable. The lease pins its registry and releases the freeze
on success, rejection or allocation exception. Native retirement callbacks may
not mutate or retire execution state; future effect owners must defer such work.

Direct FunctionId roots belong to immutable checked code, not heap storage. A
trusted retained code-root policy authenticates the arena/catalogue identity and
certifies only capture-free direct code leaves. Such leaves have no managed edges.
Unknown functions, host callables, closures and Tasks still reject before sweep;
no blanket filtering or Task/closure trace bypass is introduced. Arrays containing
those references remain unsupported pending their full joint owner.

The session will collect at completed-entry boundaries before another run, when
its registered globals and externally retained results provide the complete active
roots. Parsing and host work still remain noncollecting; an individual operation
may exceed configured capacity and fail. This is not a general safepoint, incremental
or concurrent collector. It enables repeat entry without accumulating dead prior
results, while leaving long-running bodies and async service collection unqualified.
Acceptance requires retained result/global safety, repeated allocation-heavy entry,
known code roots, unknown-root rejection without sweep, freeze/reentry refusal and
lease recovery after failures. Product-level RSS/CPU improvement remains unknown.

The private session now freezes its one registry and collects before each subsequent
entry. ComponentHeap authenticates direct-code leaf roots against the retained
program policy; no unknown root is discarded. Registered frames link the registry's
freeze/enumeration guards, so publication/transfer cannot change the snapshot even
during native retirement. The root lease restores permissions on all exits.

A lease freezes only its own registry. Independently borrowed base/parent registries
are not frozen automatically; a future multi-domain collector must lease every
participating domain and keep borrowed descriptors stable. The private session has
one registry and no additional base chain. Task/closure/native managed-edge owners
remain unimplemented; code leaves certify metadata only, not captured environments
or future callable invocation semantics after session retirement.

Evidence: `../plan/evidence/component-collection-1791534241854406000/`. Eight
commands pass: vendored parser ASan/UBSan compile, warning-as-error session compile
and run, warning-as-error heap compile and run, CMake configure, nine-target build
and nine-test CTest. Twelve product identities and unchanged primary pins are
retained; complete input closure is not authenticated. C++ and general reviews
approve the private single-domain scope without independently running the gates.

Capacity-eight repeated entry executes 100 JSON pipelines while retaining an old
result. Another case retains ordinary function roots across entry collection.
The heap retirement probe attempts scalar frame publication during sweep and is
rejected. Unknown code roots reject without sweep; rejected collection and two
selected Ready-boundary allocation failures release the freeze, while failed
sessions stay faulted. Root materialization can report OOM through bool/error;
the earlier failed fixture incorrectly required an exception and is retained.
The corrected gate preserves that runtime failure contract.

Three terminal generations were compressed and source/product hashes checked before
releasing 105,508,413 generated bytes. These are capacity/lifecycle invariants,
not benchmarks. Midbody, host, async, multi-domain and general function/Task/closure
collection, allocation recovery inside one operation, incremental/concurrent GC,
ordinary bootstrap and product performance remain unqualified. No RSS/CPU/Node
improvement is claimed for entry-boundary collection.

## Allocation-budget safepoints

The execution driver must collect during long-running bodies, rather than only
between entry calls. Heap publication accrues a saturating allocation debt;
successful sweep clears it. A general soft budget (half the configured entry limit,
minimum one) requests collection. Exhausted slots are checked separately before
allocation-capable instructions, not as a persistent budget trigger. Failed
publication and rejected collection do not reset debt. This policy applies to every managed
entry kind; it has no JSON/workload identity, cache or prepared path.

At the top of the iterative driver, all preceding native work/construction and
call transitions have completed. Registered caller/callee frames, globals and held
results then provide consistent complete roots. Collection runs there under the
existing domain lease before further execution. Scalar instruction quanta contain
no managed allocation; native parsing/serialization still cannot collect mid-call.
An individual operation exceeding hard capacity still fails normally.

This bounded policy is an initial general collector trigger, not a tuned performance
claim or an incremental/generational design. Roots conservatively retain initialized
SSA/local values; liveness retirement is a separate ownership design. Acceptance
must execute a repeated allocating loop within one entry at bounded capacity,
preserve held values across safepoints, retain allocation-failure behavior, and
keep unknown Task/closure/domain edges rejected. Product switching and Node metrics
remain separate; allocation debt does not measure malloc bytes or live memory.

The driver now collects at stable boundaries within an entry. Successful publication
accrues debt; a completed sweep consumes it. The initial full-slot condition would
have retraced an unchanged all-live heap repeatedly even without allocations.
Review identified that cost; the policy now separates soft-budget collection from
allocation-capacity slow paths. Literal and immutable array construct/write/append
publish managed entries; native handler bindings declare whether they may allocate
(ParseValue/StringifyValue true, IsValid false). Pure scalar/record/optional/code
operations do not request capacity collection solely because the heap is full.
Hard-capacity failure remains explicit after the attempt.

[Go's GC guide](https://go.dev/doc/gc-guide) explains the CPU/memory trade-off and
heap goals based on live data, roots and new allocation. The adopted mechanism is
pacing collections against new allocation rather than repeatedly scanning an
unchanged live set. VJ's initial trigger counts entries, not bytes, and is not Go's
adaptive/concurrent collector. Byte goals, large-object accounting, liveness-based
root retirement and measured pacing remain unqualified; the half-limit budget is
not presented as an optimal policy.

Evidence: `../plan/evidence/component-safepoints-1791535152808596000/`. Eight commands
pass parser/session/heap ASan/UBSan compilation and runs plus nine-target CMake/CTest.
One admitted entry performs 100 allocating parse/stringify/validation loop iterations
at capacity eight, preserving its final counter and output. Debt, rejected collection,
failed publication, reuse and unchanged full-live-set checks pass. Prior retained
result, direct-code/freeze and selected failure gates also pass. Twelve product
identities and unchanged primary pins are retained; complete input closure is not
authenticated. C++ and general reviews approve the initial trigger without independently
verifying the acquisition. This loop is a capacity/correctness fixture, not a benchmark.

Both terminal acquisitions were compressed and byte/hash verified before retiring
82,866,195 generated bytes. Native parsing remains noncollecting; an individual
operation can exceed hard capacity and fail. Task/closure/other native domains,
async safepoints, moving/incremental GC, ordinary bootstrap and Node-class performance
remain incomplete. No product throughput, latency, CPU or RSS improvement is inferred.


## Traced node values before Task ownership

A terminal Task result cannot remain an unconditional activation root: doing so
would retain the result even when the Task itself is unreachable. A strong
node-to-reference-authority link also risks a runtime-to-node-to-runtime ownership
cycle. This is a design requirement for the replacement Task owner, not a measured
leak diagnosis of the ordinary product.

`ComponentOwnedValue` stores an immutable canonical component range and traversal
scratch. The type graph is retained strongly; the exact reference authority is
weak. Borrowing and enumeration require the execution thread and a live authority,
validate active references, and retain the authority only for the synchronous
operation. Callback spans cannot escape, collect, or reenter. Wrong-thread calls
must be rejected before acquiring authority ownership. Arena equality does not
substitute for exact authority identity. Expired or swept references fail access.

[The Rust Rc/Weak documentation](https://doc.rust-lang.org/std/rc/index.html)
explains why strong ownership cycles require non-owning back references and why
upgrading a weak reference can fail after owner destruction. VJ adopts that owner
relationship using C++ weak pointers, while language heap reachability remains
traced. Reference counting alone is not the managed graph collector. The cost is
an authority upgrade and reference validation per borrow/scan, plus one immutable
buffer copy at seal; no performance benefit is claimed for this prerequisite.

`ValueConstruction::seal` validates completeness and allocates the result before
unregistering the producer. Failure leaves the producer rooted and writable.
Success consumes the producer. The receiver must publish the result into a traced
node without collection in between. Merely holding the C++ storage is not a GC root.
The eventual Task collector must visit it only from reachable Task nodes; a joint
Task/heap worklist and authenticated settlement/resume are still unimplemented.
This cannot be wired into production asynchronously without those owners.

This belongs in the execution core because backend and automation asynchronous
results require correct lifetime and complete type representation. Explicit root
and authority contracts make agent inspection and repair possible. No new VJ API,
platform feature, fallback execution selector or boxed conversion is introduced.
Acceptance covers tagged multiword values, zero-width values, incomplete seal,
exact authority rejection, read-only borrowing, throwing enumeration, thread
rejection, collection reachability and authority expiry. Complete allocator fault
injection for sealing and joint Task collection remain additional acceptance work.


Evidence: `../plan/evidence/component-owned-value-1791536108872399000/`.
Five commands pass warning-as-error ASan/UBSan construction compilation/run,
CMake configuration, nine component targets and nine CTest cases. The new gates
cover a six-word tagged record with three live references, zero-width Null,
incomplete sealing, exact authority identity, explicit tracing, unreachable
reference collection, expired authority, reentry, wrong-thread borrowing and
throwing enumeration. The legacy ValueStore in this test is only the reference
validation/collection fixture, not a product adapter. Allocator fault injection
specifically at seal allocation is not covered. Primary hashes are unchanged;
the complete build input closure remains unauthenticated. C++ review approved
the repaired guard order; general review reported no additional issues. Neither
review independently executed the acquisition.

The successful predecessor retains the version before guard-order repair.
Both terminal source archives and product identities were byte/hash verified,
full generated inventories compressed and verified, and 36,591,280 generated
bytes retired. No Task scheduler, joint Task/heap collector, async product
cutover or Node comparison was validated by these component acquisitions.


## Task state and joint reachability design

The existing component heap explicitly rejects Task edges. Canonical results
cannot enter async execution until Task identity, settlement and cross-domain
reachability share an owner. This stage introduces a Task node store and replaces
the component heap's private mark loop with one collector for both domains.
It does not yet implement a scheduler, async entry execution or await resumption.

| Boundary | Invariant |
| --- | --- |
| Task identity | Separate arena, slot and generation; recycled slots never authenticate old resolvers |
| Task shape | Exact admitted Task node and completion child, not runtime name matching |
| Settlement | Store-issued resolver, Pending to one terminal state; no repeated settlement |
| Fulfillment | Complete immutable component result with exact shapes and reference authority |
| Failure | Runtime diagnostic owned as native text; language Result values remain ordinary typed success values |
| Cancellation | Terminal Cancelled state; no callbacks or active frame disposal in this storage stage |
| Active work | Scheduler must retain explicit Task/frame roots until terminal; a resolver alone is not a managed root |
| Completed result | Traced only through reachable Task; no unconditional registration |
| Collection | One iterative heap/Task worklist, mark before visiting children, validate before either domain sweeps |
| Publication | Noncollecting, all fallible work before mutation; no user callbacks |
| Lifetime | Runtime owns stores; stores and immutable results weakly refer to the common reference authority |

[V8's JSPromise source](https://github.com/v8/v8/blob/main/src/objects/js-promise.h)
uses pending/fulfilled/rejected state and distinct meanings for pending reactions
and terminal results. The useful mechanism is making settlement and result lifetime
explicit in the managed graph. VJ retains a typed completion instead of JavaScript's
uniform tagged result, and adds cancellation as a runtime state rather than claiming
Promise compatibility. A state enum plus result/diagnostic ownership is initially
simpler than overlaying reaction storage before reactions exist.

[Rust's Future contract](https://doc.rust-lang.org/std/future/trait.Future.html)
separates Pending from Ready and wakeup from polling; it warns against repeatedly
polling inert work. VJ therefore keeps the node store separate from scheduling.
This stage does not run a loop that polls all pending Tasks. Scheduler roots,
dependency/waiter edges, authenticated await continuations, cancellation cleanup and
native completion dispatch must be implemented before async product admission.

The collector acquires exclusive mutation guards on both stores, materializes
external roots, and traces typed array elements and reachable terminal Task results.
It reserves both free lists before the nonthrowing sweep. Invalid/stale/foreign
edges, failed enumeration and allocation exceptions abort without reclaiming either
domain. The caller must hold the registered root-domain collection lease; callbacks
may not mutate or dispose registered activations during sweep. Native cleanup
requiring such actions must be deferred by its future owner.

Arrays use a weak bound reference authority to validate Task/function edges. Ordinary
heap references retain local validation. Unknown closure/code edges remain rejected
unless the existing direct-code policy certifies an immutable leaf. Standalone heap
collection delegates to the same collector with no Task domain and rejects Task
roots. This is one tracing implementation, not a second execution selector.

Expected benefit is enabling the full component representation through async values
without converting results into old scalar/boxed slots or retaining every settled
Task forever. This is a structural expectation, not an estimated throughput gain.
Tests must cover multiword/zero-width results, typed mismatch, foreign/stale handles,
duplicate settlement, failure/cancellation, Task chains/cycles, array-to-Task edges,
reachable-result retention, unreachable cross-domain reclamation and failure before
sweep. Core placement is justified by backend/automation lifecycle correctness;
explicit state/authority contracts make verification and agent repair bounded.


Implementation and evidence: `../plan/evidence/component-tasks-1791536740353009000/`.
The replacement session now owns the Task store, binds the common weak reference
authority, validates typed Task references and collects through the unified
collector. It still rejects asynchronous entry/call execution; no Task is scheduled
by this storage integration. The heap-only mark loop was removed. Its existing
standalone API delegates to the same collector without a Task owner.

Five commands pass warning-as-error ASan/UBSan Task compilation/run and ten-target
CMake/CTest. Tests cover selected allocation failures during seal/mark/free-list
preparation, terminal states, duplicate and stale resolver rejection, complete
multiword/zero-width results, wrong authority/thread, Task self-cycles, a 2,000-node
Task result chain, arrays containing Tasks and unreachable cross-domain reclamation.
Review found raw Task node-index comparison incompatible with retained alias edges;
canonical identity comparison now matches heap validation. Added original alias
edges through records, Task completions and arrays pass publication and tracing.
Both source reviews approve the repaired scope, without independent test execution.

Eleven product identities per acquisition and unchanged primary source hashes are
retained; complete build input closure is not authenticated. The successful
predecessor preserves the pre-repair source and results. Both terminal archives
and product inventories were hash/byte verified before retiring 38,525,751 generated
bytes. No ordinary product binary or Node metric was changed or measured here.
Active work roots, waiter/dependency edges, resume authentication, cancellation
cleanup and native completion scheduling remain the next async integration gates.


## Await registration and event-driven resume boundary

Admitted CFG already requires an async suspension's exact Task completion type,
a dedicated resume block, and one leading ResumeValue instruction. The component
cursor currently stops at Await without an owner. The next boundary uses those
facts directly: the cursor issues a unique await proof for its current dynamic
suspension, registers a one-shot readiness token on the exact Task, and retains the
registered frame until resume/cancellation. It does not copy live values into a
single-word continuation or reevaluate static types on each wake.

A local ready queue owns intrusive links, while await owners retain tokens and
tokens retain queue state. Task nodes weakly hold readiness tokens. Settlement
queues live tokens without allocating or executing callbacks; cancelled/dead tokens
are inert. Registration on an already-terminal Task queues immediately. Tokens bind
once to a Task, coalesce notification and can be consumed only through queue pop.
This is execution-thread-only; native worker completions will need a separate
thread-safe inbox before they can settle Task state. It is not a cross-thread Waker.

[Rust's Waker contract](https://doc.rust-lang.org/std/task/struct.Waker.html) separates
executor notification from future execution and permits wake coalescing. VJ adopts
the notification/ready-queue relationship, with one-shot tokens for immutable Task
settlement. A wake does not execute the continuation. The cost is one token allocation
and a weak registration per await; no scan of all sleeping activations is required.
An intrusive queue makes enqueue/pop/cancel independent of waiter count. Pending
Task weak registrations are compacted when full so cancelled waits do not grow
without limit in a long-lived Task. These are mechanism choices, not benchmarks.

Resume requires the issued activation, frame, await epoch, Task authority and a
consumed queue token. Fulfilled words are validated and staged in ValueConstruction,
then atomically published into the admitted resume SSA range. Only after publication
succeeds does the cursor enter the resume block past ResumeValue. Void completion
publishes no range. Rejected/cancelled dependencies fault the awaiting activation
through runtime diagnostics; ordinary typed Result values retain their language
semantics. A rejected/stale/failing resume cannot partially change cursor state.

Cancelling an await removes its ready notification and faults the local activation;
it does not cancel a shared dependency. The activation owner must then dispose its
frame/call stack after resource cleanup. Dropping a proof cancels its notification;
it does not mutate a possibly destroyed cursor. Registered frames conservatively
retain initialized SSA values; liveness retirement remains separate work.

This core boundary is needed by backend/automation async work and gives agents an
explicit place to inspect lost wakes, stale resumes and result ownership. Acceptance
covers admitted multiword/void resume, pending and pre-settled registration, multiple
waiters, cancellation, failure, collection while sleeping, replay across dynamic
suspensions, wrong frame/owner/thread, allocation failure and ready-token disposal.
A scheduler/job registry, async spawn maps, synchronous parent-stack ownership and
native cancellation/completion remain required before product async cutover.


Consumed await proofs release their frame and Task-store pins immediately, retaining
only inert authenticity/notification metadata. Keeping a consumed proof for replay
checking must not keep retired activation roots alive. The cursor still owns its
frame during result publication, so retiring proof pins cannot dispose the active
frame mid-operation. Notification state can outlive the ready-queue wrapper safely;
its intrusive links remain owned by retained tokens and detach at disposal.


Await boundary evidence: `../plan/evidence/component-await-1791537837272466000/`.
Five commands pass warning-as-error ASan/UBSan await compilation/run and eleven-target
CMake/CTest. The fixture publishes actual admitted bodies, including an async
record completion and Void completion; it uses the component cursor and Task
collector directly, not the ordinary product bootstrap. Gates cover two waiters,
pending and pre-settled registration, collection while waiting and after settlement,
wrong owner/frame/thread, dependency rejection/cancellation, local cancellation,
queued/pending proof disposal, retained notification state past queue destruction,
selected allocation failures during registration/resume, and sixteen resumes at
the same static suspension site. Old proofs are rejected; retained consumed proofs
no longer prevent result reclamation after cursors retire. No scheduler timing,
throughput, fairness, native worker dispatch or product acceptance is inferred.

Both reviews approve the boundary; C++ review also approves consumed-pin retirement
and added lifecycle gates. Reviewers did not independently run the acquisition.
Twelve product identities per successful acquisition and unchanged primary hashes
are retained; full build input closure is not authenticated. The first compile
failed because the new fixture used a nonexistent HEAP storage enum; it now uses
the existing HANDLE ABI classification while full record words remain in component
storage. That failed receipt and the first successful revision remain archived.
Verified compressed source/product inventories preceded retirement of 50,190,422
generated bytes. Job registration, async spawn binding, suspended parent stacks,
native inbox/cancellation and ordinary product performance remain incomplete.


## Independent async invocation ownership

Frozen direct-call maps currently reject asynchronous callees before execution.
An async signature returns Task<T>, while the callee body completes with T. The
same canonical parameter-map owner will distinguish those two roles: caller
receiver matches Task<T>, body completion matches its exact admitted child. A
synchronous call owner cannot accept an async map. The component cursor exposes
Spawn separately from ManagedCall and does not allow generic native completion
to bypass its issuance proof.

The async invocation owner prepares a fresh registered callee, copies complete
argument ranges, creates a store-issued resolver, and registers the active Task
handle in the same root domain. The scheduler must retain this owner from preparation
through terminal execution, including discarded caller receivers. Preparation and
caller acknowledgement remain separate: a job can be staged before publication,
but may execute only after the caller accepts its Task. Dynamic activation/site/epoch
proofs authenticate acknowledgement. After acceptance, the owner does not retain
its caller and does not install synchronous parent/child links.

[Rust's spawn contract](https://doc.rust-lang.org/std/thread/fn.spawn.html) explains
why spawned work and returned values must remain valid after the caller ends.
The adopted principle is independent ownership of invocation inputs and results,
not creating an OS thread per VJ Task or importing Send semantics. VJ copies typed
value components and shares existing immutable referenced backings under the common
collector authority. Native capabilities and mutable shared cells still require
their explicit owners; this mechanism does not silently copy those owners.

The prepared Task is an active external root even before its caller publishes a
receiver. This prevents collection during scheduler staging from invalidating a
resolver. Full typed return words are sealed into the Task only after the exact
callee activation reaches Return. Publication precedes retirement of callee/frame
and active Task roots. Cancellation or rejection settles once and retires roots;
remaining synchronous children retire deepest-first. A completed proof releases
runtime pins and cannot retain managed results merely as historical metadata.

Failures before publication leave caller data/cursor unchanged. A candidate callee
belongs to the invocation transaction once it creates a Task; rollback can retire
that frame, so callers must allocate a fresh callee for a retry. No source function
executes during preparation. The public language has no new API or special run lane.
Scheduler job insertion, ready dispatch, parent-stack suspension, native completion
inbox and cancellation acknowledgement remain subsequent gates. Ordinary session
execution still rejects unowned Spawn until those job owners exist.

This belongs in the core for backend and automation task lifetimes. One canonical
frozen argument map avoids duplicated semantics; explicit Prepared/Running/terminal
states and active root registrations make inspection and repair bounded. Expected
benefit is removing scalar/boxed async argument and return conversions from the
replacement path. Allocation/copy costs and overall Node multipliers remain
unmeasured. Acceptance must prove multiword and Void arguments/completions,
independence after caller retirement, prepared/active collection, discarded results,
issuance replay rejection, wrong owners/generations, rollback and allocation failure.


Async invocation evidence: `../plan/evidence/component-spawn-1791539340969120000/`.
Five commands pass warning-as-error ASan/UBSan spawn compilation/run and twelve-target
CMake/CTest. Actual admitted async call maps publish Task results and copy full record
parameters into both callee SSA/local ranges. Prepared callee execution is gated until
caller acknowledgement. An active invocation survives caller retirement and collection;
its exact returned activation seals the full result before retiring roots. A zero-width
record parameter and Void completion also pass. Tests cover prepared/running cancellation,
rejection, prepared destruction, incorrect caller/callee/completion identities and
selected allocation failures during preparation/publication/finish.

The integrated fixture follows admitted async call -> Task -> suspension -> child
record completion -> queued notification -> full record resume/return, collecting
at pending and settled boundaries. Its caller still roots the input; independent
lifetime tests separately establish invocation survival after caller retirement.
No job scheduler or ordinary product bootstrap runs in these fixtures. Both reviews
approve the owner; C++ review additionally approves negative and integration test
deltas. Neither reviewer independently executed the acquisition.

Thirteen product identities per successful revision and unchanged primary hashes
are retained; complete build input closure is not authenticated. The first run
failed on a malformed fixture that omitted the SSA definition for a non-Void
call. The corrected case keeps the normal Task SSA, ignores it through normal caller
return and retires the caller; admission was not loosened to make the test pass.
That failed receipt and the first successful revision are archived. All terminal
source/product/inventory bytes were verified before retiring 62,774,453 generated
bytes. The session still rejects Spawn without a job owner. Scheduler/job admission,
async entry driving, native completion/cancellation and other execution domains
remain incomplete; Node startup/CPU/throughput/p95/RSS are not remeasured here.


## Session-owned cooperative jobs

The next session driver replaces its single transient call stack with a registry
of stable owned jobs. Each job retains its synchronous frame stack, optional async
invocation and optional await proof. FIFO runnable identifiers schedule jobs; a
ready-token-to-job map identifies only notified sleepers. There is no scan that
polls every suspended frame. Registry identifiers never recycle within a run.

Spawn stages the callee cursor, invocation owner, registry insertion and runnable
queue insertion before acknowledging the caller. The child cannot execute while
Prepared. Parent execution then continues independently. A synchronous call pushes
onto the same job stack; if its executing async descendant awaits, the whole stack
stays rooted in that job. Completion returns through existing authenticated call
maps or settles the independent invocation. The entry's completed frame is retained
while detached jobs finish, so collection cannot invalidate the exported result.

A turn has a bounded component-step budget across all host/aggregate/global/call
boundaries. Resetting a scalar quantum at every effect would let an allocating
loop monopolize execution. Cursor boundaries therefore report steps consumed
(including control-flow visits), and the driver carries remaining budget across
effects. Runnable jobs return to FIFO order on exhaustion. Notifications enqueue
only their registered jobs. This is cooperative single-thread scheduling, not a
claim of OS preemption, Node microtask ordering or measured fairness under I/O.

[The Node event-loop description](https://nodejs.org/en/learn/asynchronous-work/event-loop-timers-and-nexttick)
separates callback queues and loop phases, while [Rust's Future contract](https://doc.rust-lang.org/std/future/trait.Future.html)
requires wake-driven progress instead of repeatedly polling dormant work. VJ adopts
ready queues and retained continuations, keeping native worker completions outside
the execution thread until a future inbox owner validates them. The initial driver
runs a closed computation graph to quiescence. No runnable/notified jobs with live
sleepers is an explicit unresolved dependency error, not a busy wait. Native Task
producers remain unsupported at this stage, so this does not discard pending I/O.

Runtime execution errors fault the whole session and retire all jobs, matching the
existing component session's failure contract. Typed Result values are normal values.
This stage does not add exception handlers or an unhandled-rejection policy. Await
proofs are disposed before child-first stack teardown, followed by invocation
cancellation. All teardown occurs after collector/root leases unwind. Registry roots
are owned invocation/frame registrations, never a borrowed pointer into a local
registry retained by an exported result.

Task publications accrue allocation debt independently of heap publications. Joint
sweep consumes both debts; Task capacity triggers collection before another Spawn.
Otherwise allocation-only-in-Task loops would fail despite reclaimable completed
nodes. Active job handles remain roots; a genuinely full live set still fails.

Core placement supports backend/automation task execution and gives agents a single
job lifecycle to inspect. Expected benefit is full typed async execution without
boxed continuation/argument conversions; no performance multiplier is estimated.
Acceptance covers async entry, nested async and synchronous stacks, fan-out, repeated
Task reuse at bounded capacity, retained results, fairness across effect boundaries,
quiescence errors and allocation failures during staging/resume/teardown. Ordinary
product bootstrap, native completion/cancellation, closures/shared cells and Node
measurement remain separate required gates.


Cooperative session evidence: `../plan/evidence/component-scheduler-1791541054452942000/`.
Six commands pass yyjson and warning-as-error ASan/UBSan scheduler compilation/run
plus thirteen-target CMake/CTest. Async entry drives a synchronous delegate that
spawns a JSON Task; the Task returns the complete tagged JsonValue to awaited
resumption and serialization. Invalid JSON retains the established Null result.
The returned registered frame remains valid after session destruction. Fifty
repeated async runs at capacity eight preserve a held earlier result. A Task-only
100-iteration entry completes at four Task slots, validating Task debt/reuse without
heap publications as a trigger.

Additional fixtures create thirty-two simultaneously live detached children, verify
their effects complete before the next run, and exercise job-map growth. A ten-thousand
iteration loop with global effects observes a sibling Task's side effect before
loop completion, covering budget preservation across effect boundaries. A detached
child's capacity failure after entry return faults the session instead of returning
an earlier successful result. A Task that awaits itself reaches an explicit
unresolved-dependency failure and rejects a second run. Selected allocation failures
exercise registry/stack/notification/result staging and unwind. Prior deep synchronous
stack, initializer, scalar/aggregate and retained-result gates still pass. These are
correctness fixtures, not throughput, fairness-under-I/O or memory benchmarks.

Both source reviews approve the implementation; C++ review also approves additional
fanout/fairness/dependency coverage. Neither independently ran acquisitions. Fifteen
product identities per acquisition and unchanged primary hashes are retained;
complete build input closure remains unauthenticated. All three successful revisions
were compressed and byte/hash verified before retiring 127,010,199 generated bytes.

Current facade inspection (`engine/cpp/src/cpp_product_runner.cpp`) still constructs
CheckedProgramSession; its source identity is retained separately in the final
receipt. The component session is not the ordinary product runtime. No ordinary
binary was built or benchmarked here. Native pending producers require a persistent
execution/inbox owner before waiting can become I/O-driven; closure/shared-cell,
remaining native bindings, product switching and Node comparison remain incomplete.


## Native completion inbox and shutdown boundary

Native workers must not retain component frames, reference authorities or managed
handles. Their completion transport is a bounded typed native inbox: an execution
owner reserves a slot and issues a move-only producer ticket before dispatch.
Host-defined payload types must contain only independently owned native data, have
nonthrowing move/destruction, and perform no inbox/VM callbacks in those operations.
A payload may contain native SQL rows, bytes or other structured data; the inbox
does not force a boxed VjValue vector or a serialization format.

The worker can post success, a numeric failure, or acknowledge requested cancellation.
Ticket destruction reports abandonment when no completion was posted. Every terminal ticket action (post, fail, cancellation acknowledgement or
destruction) must occur only after native work and borrowed-resource use ends.
Keeping an already-posted ticket alive does not preserve producer accounting.
Abandonment is not a substitute for interrupting a still-running operation.
No posting path allocates queue storage. Slot/generation and exact channel identity
reject stale, duplicate or foreign completions. Physical producers and queued
deliveries are counted separately. A consumed slot can be reused only with a new
generation; exhausted generations retire permanently.

The loop owner alone reserves, requests cancellation, consumes deliveries or waits.
Workers only mutate inbox-native state under a mutex and notify a condition variable.
There are no executable callbacks under that lock. Cancellation before delivery
changes its outcome to Cancelled, including results already queued; cancelling after
consumption fails. Closing rejects admission, requests producer cancellation and
invalidates queued success, but remains unacknowledged until producers finish and
queued deliveries drain. A wait timeout never declares a producer cancelled or
finished. Destroying the inbox leaves late worker tickets harmless via weak native
state; it does not claim native work has stopped or resource shutdown is complete.

[libuv's worker scheduling contract](https://docs.libuv.org/en/v1.x/threadpool.html)
places work on workers and after-work processing on the loop thread. Its
[async handle contract](https://docs.libuv.org/en/v1.x/async.html) permits coalesced
wakeups, so queues rather than wake counts must be the source of truth. VJ adopts
that separation, explicit delivery state and mutex visibility; this initial inbox
uses a condition variable, not a libuv handle, and does not infer one completion
per notification. A future event-loop hook must wake the loop after publication
without moving managed-value construction onto a worker.

The future native operation owner retains Task/root/resource leases separately,
looks up an authenticated inbox delivery, constructs complete typed values on the
execution thread and settles the Task. Those roots cannot be released merely on a
cancellation request; physical acknowledgement is required. This transport does
not yet bind filesystem/database/network workers or replace the closed-graph
session wait. Persistent session jobs and native operation ownership are still
required before ordinary I/O execution and product cutover.

Core placement gives backend/automation a bounded completion and shutdown protocol;
explicit dispositions and generation checks make verification/repair possible.
Expected benefit is safe off-thread work with full native data, not an estimated
CPU improvement. Acceptance includes concurrent producers, bounded admission,
ordering, duplicate/stale/foreign rejection, cancellation/close races, abandonment,
late posting, wrong-thread owner access, wait timeouts and posting under allocation
failure. No native resource-release or performance completion is claimed by inbox
transport tests alone.

## Native completion inbox implementation and validation

`native_completion_inbox.hpp` now implements the bounded native transport with
preallocated slot storage and intrusive FIFO index links. The execution thread
reserves, cancels, pops and closes; move-only weak-state tickets publish on native
workers. Mutex-protected slot/generation/channel authentication rejects foreign,
stale and duplicate operations. Cancelled or queued entries retain capacity until
terminal publication and consumption. Terminal actions require native work and
borrowed-resource use to have ended; keeping a posted ticket alive is insufficient.
A cancelled success carries no language-visible payload. Numeric failures and
abandonment need no queue allocation. Generations retire rather than wrap.

The initial acquisition `../plan/evidence/native-completion-inbox-1791542267233041000/`
passed warning-as-error ASan/UBSan compilation/run and fourteen-target CMake/CTest.
The final acquisition `../plan/evidence/native-completion-inbox-1791542388747808000/`
passed seven commands, adding actual ThreadSanitizer compilation/run. Coverage
includes capacity/FIFO, channel/generation identity, duplicate terminal actions,
cancellation before/after queuing, delayed physical acknowledgement and timeout,
close admission, overwritten/destructed tickets, late publication, thirty-two
concurrent producers, execution-thread affinity, allocation failure during worker
publication and owner consumption, and sixty-four contended post/cancel/close
runs. A latch-controlled native payload allows owner disposal to overlap a
publication; destructor lock contention is not guaranteed on every run. These
finite tests do not prove exhaustive race freedom.

Both source reviews approve; the C++ reviewer approves the added contract/test
delta. Reviewers did not independently run commands. Primary source pins remained
unchanged within each acquisition; complete build input closure is not authenticated.
Fifteen/sixteen generated product identities and restored source/inventory hashes
were verified before retiring 40,369,511 generated bytes.

Inbox quiescence covers reserved producers and queued deliveries under the native
terminal-action contract. It does not prove thread joins, external lease retirement
or disposal of already-popped payloads. Capacity bounds item count, not bytes;
binding-level payload limits remain required. Payload moves/destruction must be
native-only, nonthrowing and nonreentrant into inbox/VM, and may run on a worker
when native State outlives its owner. This trusted binding contract is not enforced
by C++ type traits.

No component session or ordinary facade uses this inbox yet. Next integration
requires a native operation registry retaining exact Task/root/resource leases,
execution-thread typed result construction/settlement, and persistent job/wait/close
ownership. Closure/shared-cell and remaining native bindings also remain open.
This transport closes a required lifecycle boundary; it is not an independently
confirmed throughput hotspot. No new ordinary binary, startup, CPU, throughput,
p95 or RSS result was acquired, and the Node-relative gap remains unproved.

## Native operation ownership and typed completion contract

The next owner combines native inbox tickets with execution-local Task resolvers,
registered Task/captured-value roots and native resource leases. Workers receive
only a ticket and independently owned native input; the registry, resolver, root
domain and managed references stay on the execution thread. Each operation retains
its Task and optional immutable full-component captured value until terminal native
publication is consumed and Task settlement succeeds. A captured value has exact
canonical shape/reference identity; it is traced through the operation registration.

A bounded dense operation table uses the authenticated inbox slot plus the complete
channel/generation handle. The registry does not scan all operations per completion.
Native result construction consumes a complete admitted Task result shape. A native
binding supplies the conversion on the execution thread, using registered
ValueConstruction; the existing resolver verifies canonical shape/reference owners
and seals before publishing terminal Task state. No boxed ValueStore conversion
or test-only result shortcut is introduced.

If conversion, rejection text or result sealing fails/throws, one popped native
delivery remains retained with its operation roots/resource lease for retry. New
admission is rejected while that delivery is unpublished, preventing reuse of its
transport slot before the dense operation owner retires. Cancellation of that
retained delivery remains possible. Requesting close rejects new work, requests
cancellation of outstanding producers and converts any uncommitted delivery to
Cancelled. Closing does not infer physical completion from a timeout. Draining
closing completions cancels their Tasks without converting native results.

Every terminal ticket action must follow the end of native work/borrowed-resource
use. Only then, and after Task settlement, may the execution owner detach roots and
release resource leases. Inbox quiescence does not prove joins or native resource
shutdown. Bindings must join/retire their workers separately. Destroying a registry
with retained operations is a contract violation, rather than silently releasing
managed roots while native work continues. Session error/close integration must
therefore request close and drain producers before registry destruction.

The owner guards wrong-thread calls, collection/enumeration mutation and reentry.
Result builders may collect using the registered root domain but must not reenter
the registry or retain borrowed captured-word spans. Native lease destruction must
not reenter the registry/VM and must be nonthrowing. A conversion callback cannot
claim physical shutdown or runtime performance improvement.

Core placement serves backend/automation I/O and explicit root/lifecycle reasoning.
Expected gain is eliminating generic native-result boxing at the eventual product
cutover, not a measured multiplier. Acceptance must exercise full record and Void
results, GC while work/result construction is pending, discarded caller handles,
resource release ordering, cancellation/close/late failures, OOM/retry, canonical
identity and foreign owners. Ordinary facade/performance remains a separate gate.

### Native retry/root review corrections

Conversion receives a const native payload and must leave it unchanged until Task
settlement; a moved-from source cannot support a correct sealing-OOM retry. The
returned construction must belong to the exact operation ConstructionRoots as
well as its canonical layout/reference/completion identity. Using another root
registry with the same authority does not protect newly constructed results when
the operation domain collects. ValueConstruction also revalidates active managed
references at complete publication/sealing, rather than treating initialization
bits as proof that earlier handles remain live. These checks reject a reference
swept after write without consuming the registered producer.

## Native operation owner validation outcome

`component_native_operations.hpp` now integrates the native completion inbox with
the existing component Task store and construction root registry. Active operation
registrations trace discarded Tasks and optional complete captured values. Native
leases remain on the execution thread. Authenticated slot/channel/generation
lookup is dense; worker tickets carry no managed owner. Result builders receive
const native data and publish through exact-root-domain ValueConstruction. Native
error and abandoned producers become rejected Tasks; cancel/close retains pending
ownership until native terminal acknowledgement and execution-thread settlement.
Conversion, rejection or sealing OOM preserves native delivery/root/lease ownership
for retry; new admission cannot reuse a retained delivery's dense slot.

The first acquisition `../plan/evidence/component-native-operations-1791542964948002000/`
passed its commands but is not accepted: review found mutable retry input and
missing result root-registry authentication. Both were fixed. Publication completion
now validates active references; the next acquisition
`../plan/evidence/component-native-operations-1791543154235307000/` passed sanitizer
runs but failed the old zero-reference-validation assertion. The regression now
requires exactly one active reference at adoption and three at record commit, and
verifies validator OOM preserves the previous public destination before successful
retry. The transfer copy itself still uses preallocated storage. No correctness
check was dropped to preserve the old expectation.

Final acquisition `../plan/evidence/component-native-operations-1791543357432948000/`
passes seven commands: warning-as-error ASan/UBSan compile/run, actual TSan
compile/run, CMake and seventeen-target CTest. Native owner coverage includes full
record/NUL text and Void completion; collection during native wait and result
construction; discarded caller handles; deferred resource release and await
notification; native failure/abandonment; retry and retained-delivery cancellation;
close acknowledgement; allocation/sealing/rejection OOM; exact canonical/reference
owners, wrong root domain with the same authority, stale-after-write sealing,
immutable exact-input retry, wrong-thread/reentry/frozen-root rejection and repeated
slot reuse. These component fixtures do not prove worker joins, production native
bindings, payload byte limits or session error/close integration.

Both source reviews approve the repaired implementation; C++ review also approves
updated regression expectations. Neither reviewer ran acquisitions independently.
Primary pins remained unchanged per run; complete build input closure is not
authenticated. Source restoration, generated identities and compressed full
inventories were verified before retiring 84,622,655 generated bytes across
all three revisions, including failed evidence.

The ordinary facade still uses CheckedProgramSession. ComponentExecutionSession
still needs persistent native host/jobs/wait/close integration, as well as remaining
closure/shared/native bindings and ordinary cutover. No new ordinary binary or
startup/CPU/throughput/p95/RSS measurement exists. This completes a replacement
native lifecycle owner and repairs two correctness boundaries; it does not qualify
the overall performance goal or assign the historical CPU gap to native scheduling.

## Component filesystem host and native session driving contract

The first real native binding covers all seven admitted std.fs asynchronous
Boolean operations: exists, isFile, isDirectory, createDirectory, writeBytes,
writeBytesNew and removeFile. It reuses only native_filesystem_call, whose detached
paths/bytes/results contain no language heap/Task owner. The old ValueStore/worker
queue/scheduler bridge is not a replacement fallback. Host binding freezes exact
argument/result shapes, and the pool is created lazily at the first actual call.

A bounded native pool owns detached requests and weak completion tickets. The
execution owner charges path/working-directory/content bytes against a native
budget until acknowledgement/settlement. Workers release request storage before
the terminal ticket action; a capacity slot and native byte lease therefore cannot
be reused while old input storage remains live. Closing requests cancellation,
stops admission, joins native workers and drains cancellation completions before
managed registry destruction. Cancellation does not undo completed filesystem
side effects. Hung system calls cannot be declared physically cancelled by timeout.

The component job driver drains native results before consuming Task notifications.
When no job is runnable, it waits on the native completion queue if producers
remain; otherwise an unresolved dependency remains an error. It also drains
accepted unawaited native work before returning an entry result. Errors/exception
unwind close and join native producers before native registry/heap destruction.
Typed Boolean Task results publish via registered ValueConstruction without boxed
ValueStore results. Filesystem errors become native-code Task rejection; exact
historical diagnostic strings are not preserved.

This connects a real host to the replacement session but does not select it in
the ordinary product facade. Process signals/public cancellation, additional
native services, closure/shared cells, installed/source/artifact product gates and
performance remain open. Tests must exercise real temporary-file effects, await
and unawaited drain, all operation identities, repeat/native failure/close/OOM,
byte/capacity bounds and source-snapshot/sanitizer regression. Unit fixtures are
correctness evidence, never Node performance acceptance.

## Native filesystem/session integration validation outcome

The component session now executes real asynchronous filesystem Tasks through
ComponentHostExecutor and ComponentFilesystemService. All seven existing Bool
filesystem identities bind exact admitted path/bytes/result shapes. Native workers
retain only a detached NativePool/request/ticket; pool creation is lazy and bounded.
Input storage ends before terminal publication, and execution-owned byte leases
remain charged until Task settlement. Native errors fault the drive even when
unawaited. Close requests cancellation, joins workers and drains native operations
before managed retirement. Cancellation may leave completed filesystem effects.

The driver drains native results before Task notifications and before new native
Task admission without resetting the remaining quantum. It waits on completion
when producers exist and no job is runnable; true closed-graph unresolved
dependencies still fail. Unawaited native work drains before a returned entry
result. Fault/exception guards close native work before returning/unwinding, and
explicit idle close forbids further run. Accepted earlier frames remain readable
after session close/disposal. Process signals/public cancellation and additional
native event sources are not covered by this change.

The first acquisition `../plan/evidence/component-native-session-1791544264949104000/`
failed compiling a fixture's nonexistent divide opcode. Its legitimate runtime
error fixture was replaced with an admitted dynamic-array bounds failure, not
relaxed admission. Revisions
`../plan/evidence/component-native-session-1791544493413215000/` and
`../plan/evidence/component-native-session-1791544711082075000/` passed commands
before the final byte-comparison/admission-drain update.

Final acquisition `../plan/evidence/component-native-session-1791544957447869000/`
passes nine commands: yyjson plus warning-as-error ASan/UBSan compilation/run,
actual TSan compilation/run, CMake and eighteen-target CTest. Real temporary-file
fixtures cover all seven service operations, exact binary data/truncation and
exclusive creation, invalid path and byte/capacity bounds. Admitted binary helper
fixtures exercise both write handlers, exact NUL/0xff data, caller retirement/GC
before completion, and exclusive collision without overwrite. They use embedding
parameter publication, not a source Bytes-literal path. Checked-session fixtures
exercise awaited/unawaited create/exists, absent paths, native failures including
unawaited failures, repeated drives/held results, closed/faulted reuse rejection,
array-bounds unwind and selected allocation failures across lazy creation,
publication and settlement. A real FIFO gate proves the writer entered a native
system call before close; collection preserves the pending Task, close joins work,
every transferred byte is checked and the Task becomes Cancelled. It does not
claim OS-level interruption or rollback.

C++ source review approves implementation and final coverage/driver deltas; general
review approved the initial implementation with a binary-host coverage limitation,
subsequently filled by the admitted helper fixtures. Neither ran acquisitions
independently. Per-revision primary pins stayed unchanged; complete build input
closure is not authenticated. Restored source archives, generated identities and
compressed full inventories were verified before retiring 179,554,649 generated
bytes across all four revisions, including failed evidence.

The ordinary facade still constructs CheckedProgramSession. No ordinary binary or
startup/CPU/throughput/p95/RSS measurement was produced. Remaining integration
includes callable/closure/shared-cell ownership, strings/environment/HTTP/database
and other native bindings, normal source/artifact bootstrap and product switching.
This is replacement component I/O and shutdown correctness, not overall language
performance acceptance or evidence that native scheduling caused the CPU gap.

## Captured environment and shared-cell ownership contract

Checked MakeClosure sites freeze source/target local slots, exact captured shapes,
value/shared modes and callable signature. The environment store owns canonical
full-component cells and immutable closure captures. Plain locals remain frame
ranges; only shared captures require a cell. A frame and all closures capturing
one mutable local must refer to the same cell. Value captures retain snapshots,
not aliases. Frame promotion/binding and indirect-call dispatch must consume this
metadata rather than introduce scalar shadow locals.

[Lua upvalue source](https://www.lua.org/source/5.4/lfunc.c.html) reuses an upvalue
for an existing stack location and closes it when the stack scope ends. VJ adopts
shared identity and independent lifetime. The initial typed design stores captured
cells independently of frames from first use, avoiding open-stack pointers during
suspension/return; the tradeoff is allocation for shared captures. It does not
adopt Lua's dynamic TValue representation or copy its stack protocol.

Cells carry canonical shape and optional complete owned value. Uninitialized
cells permit staging recursive environments but reject reads until initialized.
Replacing a cell seals an exact-domain registered construction before nonthrowing
publication. Closures contain by-value ComponentOwnedValue snapshots or internal
generational cell handles, plus their frozen admitted code site. No stored value
strongly owns the reference context/root registry. Context binding is weak; caller
operations upgrade exact execution-domain owners for their duration.

Callable closure payloads occupy a tagged namespace separate from direct code
indices. Process-unique monotonic native identities never recycle, preventing
accidental callable aliasing across stores sharing a logical reference arena.
These IDs do not root closures. Internal cell handles use their distinct arena,
slot and generation with permanent retirement on generation exhaustion. Cells
are not public language heap values and cannot pass as String/Array/record refs.

One joint worklist must traverse heap, Task, closure and cell edges and cycles.
Exact reference/shape/program owners are required. All trace validation, temporary
mark storage and free-list capacity preparation precede every sweep; malformed
references or OOM must leave all domains unchanged. A closure can retain Tasks,
arrays, captured function values and cells; a cell can retain a closure that
captures it. Unrooted cycles are reclaimed. Collection without the environment
owner rejects closure/internal-cell roots rather than treating them as leaves.

This stage provides frozen capture metadata, environment storage and joint GC.
Frame shared-slot binding, MakeClosure completion and indirect synchronous/async
calls still require execution integration before language closure behavior or
ordinary-product performance can be accepted. Component coverage must establish
full record/cell updates, value snapshots versus sharing, uninitialized/foreign
references, cycles across managed domains, OOM atomicity and weak-owner lifetime.
Core placement supports backend callbacks/automation continuations and explicit
agent reasoning about sharing/lifetime. No throughput estimate is asserted.

### Environment storage and collection evidence

Final acquisition `../plan/evidence/component-environment-1791546488519639000/`
passes seven commands: warning-as-error ASan/UBSan compile/run, actual TSan
compile/run, Release CMake configuration/build and nineteen selected CTest cases.
The admitted fixture freezes record and function capture facts. It uses distinct
code targets for value and shared capture modes, as existing admission requires.
No semantic guard was relaxed. Earlier failed receipts retain missing declaration
capture types, incompatible target capture modes and an incorrect aggregate layout
token; these were test-construction defects, not language changes. The first
successful revision is also retained independently.

Coverage establishes full two-word record cell replacement, immutable value
snapshots, two closures sharing one cell, uninitialized cell read rejection,
canonical callable alias acceptance, wrong callable shape rejection, wrong root
registry/foreign owner rejection and execution-thread/reentry checks. Heap array
and fulfilled Task edges retain closure environments through joint collection.
A cell/closure cycle survives when rooted and is reclaimed when unrooted. Stale
cell generations and globally distinct closure identities reject after reuse.
Allocation injection covers cell replacement, closure publication and collection;
failure preserves prior cell values or avoids every sweep, and retry succeeds.
Capacity-one fixtures cover exhaustion and reclamation. Dropping the logical
reference context releases it despite a retained environment store.

C++ review approves the implementation and final coverage delta without running
commands independently. Primary source pins remain unchanged during acquisitions;
complete transitive build input closure is not authenticated. Restored source
archive bytes, generated product identities and compressed full inventories were
verified before retiring 110,181,599 generated bytes across five revisions. Raw
commands, logs, failures, source snapshots and closeout receipts remain retained.

This is environment storage and joint tracing correctness. Shared frame binding,
MakeClosure execution and indirect calls remain unimplemented in the component
session. The ordinary facade still constructs CheckedProgramSession; no ordinary
product was rebuilt or scored. Neither this design nor its passing tests proves
the cause of the overall startup/request CPU gap or a performance improvement.

## Shared frame slots and MakeClosure execution integration

The execution boundary now needs to consume the environment store rather than
leave shared locals as rejected operations. A frame binds internal cells lazily
when a shared local is first accessed or captured. Initial parameter publication
may populate an ordinary inline local before this promotion. Promotion stages a
complete registered value and seals it into a new cell before publishing the cell
root and clearing inline initialization. Thereafter the cell is the sole canonical
local owner; generic frame read/publication/transfer/construction commit rejects
that bound slot. SSA load results remain ordinary complete component values.

Frame root enumeration traces bound internal cells, and frame retirement clears
the bindings. The retained reference authority pins the environment owner, while
cells remain managed graph nodes. Multiple captures reuse the same bound cell.
A by-value capture reads either an inline local or its cell and seals a snapshot.
MakeClosure stages all capture storage and publishes a typed callable through the
existing registered construction boundary. No collector or user callback runs
between environment publication and frame publication. Failed staging leaves
existing cells/values valid; unreachable new nodes are reclaimed by joint GC.

A dedicated environment executor checks the exact admitted program, reference
owner, root registry and current activation/frame before reading or changing a
binding. It completes SharedLocal and Closure boundaries through the activation's
existing effect/result acknowledgement. Session reference validation routes tagged
closures to the environment store, and session collection spans all four domains.
Debt/capacity checks must include environment allocation before dispatch. Existing
direct parameter transfer remains typed and shared-parameter promotion is lazy.

Acceptance requires actual admitted session construction, full aggregate shared
load/store, repeated snapshots versus sharing, frame/caller retirement, GC between
operations, invalid/uninitialized bindings and selected allocation failures. This
step does not implement indirect call/closure-callee installation, native callbacks
or ordinary facade switching, and makes no overall performance claim. Indirect
synchronous and async dispatch must consume these bindings in the following step.

### Shared-local and closure-construction execution evidence

This checkpoint supersedes the storage-only checkpoint's frame/MakeClosure gaps.
The component session now owns an environment executor, validates tagged closures
through its exact environment store and collects frame-bound cell roots jointly
with heap, Task and closure nodes. Shared LOAD/STORE and MakeClosure boundaries
execute through typed construction/effect acknowledgement. Promoted inline locals
are inaccessible through generic frame operations, including construction commit.
The physical inline range remains reserved by the current frame layout; it does
not retain another initialized value. Eliminating unused reserved ranges must be
coordinated with parameter and capture-callee installation, not a shadow fallback.

Review exposed a pressure-policy defect before acceptance: a full cell or closure
table caused collection on every shared-local operation even when that operation
needed neither node. The owning executor now reports the current boundary's actual
managed allocation needs from frozen capture maps and existing bindings. Session
capacity checks apply only to those domains. Allocation debt remains a separate
safepoint trigger; no per-operation full-live-set retry is introduced.

Final acquisition `../plan/evidence/component-environment-execution-1791547239785476000/`
passes nine commands: yyjson and warning-as-error ASan/UBSan compile/run, actual
TSan compile/run, Release CMake build and twenty selected CTest cases. Manual
admitted execution collects after every completed boundary and checks full record
updates, value snapshot versus shared capture, initial parameter-style inline
publication and promotion, generic shadow access rejection, frame retirement and
surviving captured values. Both environment tables are full and live during bound
STORE/LOAD, whose allocation plan requires neither managed node. Actual session
fixtures exercise the same operations, repeated drives/GC, retained results and
callable references after close/session destruction, and selected allocation
failures. A read-before-assignment fixture is rejected at complete static admission;
it is not forced into runtime execution by relaxing the checker.

C++ review approves ownership, pressure correction and full-cell coverage without
running commands independently. Two failed fixture revisions are retained: an
array pointer was incorrectly passed to a span root enumerator; the other expected
runtime rejection for a local already rejected statically. The successful pressure
revision and final full-cell revision remain separate receipts. Primary pins stayed
unchanged; complete transitive build-input closure is not authenticated. Source
archive restoration, generated identities and compressed full inventories were
verified before retiring 175,388,241 generated bytes across all four revisions.

Remaining work includes indirect call authentication, capture installation in
callee frames, synchronous/async closure dispatch, broader native bindings and
ordinary source/artifact facade replacement. No ordinary product was rebuilt or
measured. The pressure-policy repair is established for the component owner; no
claim is made that it explains the ordinary product CPU/startup gap or improves
its current metrics. Actual shared-parameter direct/indirect call combinations
still need execution coverage beyond the initial-publication promotion fixture.

## Typed indirect dispatch and captured callee installation

Each function freezes one target parameter map, callable signature and synchronous
or async completion contract. Each call instruction freezes only its caller argument
ranges, result receiver and expected callable shape. Indirect sites do not expand
into a caller-by-every-compatible-function matrix and do not rerun shape admission
or build transfer maps on invocation. Parameter transfer joins the two immutable
maps using the callee's existing staging storage. This separates caller and target
metadata with linear catalogue growth. Dynamic dispatch pays only target identity
lookup, frame construction and normal call/Task lifetime work.

An activation resolves an indirect value against its exact reference authority and
canonical expected shape. Tagged closures additionally resolve through the exact
bound environment store and frozen closure code plan. Only then can it issue a
synchronous call or async invocation using the selected frozen target map. Existing
private invocation epochs authenticate return or Task publication. Dynamic resolution
must not permit generic native completion to bypass the pending language call.

Parameter publication precedes capture installation in the fresh registered callee.
The installation owner validates the selected closure target, shape and root domain.
Shared captures install the same internal cell root; value captures copy a complete
snapshot into callee-local typed storage. Caller closure roots protect the source
through this noncollecting handoff; afterward the callee's independent roots retain
its captured state. Installation failure cancels the new invocation and unwinds its
callee, without advancing or publishing a result to the caller. Suspended async
callees retain captures after caller retirement, and synchronous return publishes
before dropping callee roots. No permanent scalar/ValueStore adapter is added.

Acceptance requires actual admitted direct and indirect parameter/capture execution,
returned closures, shared mutation across repeated calls, value snapshots, aggregate
capture and parameter preservation, sync/async result equivalence, suspension/native
completion with caller retirement, GC under pressure, identity/root-domain rejection
and selected OOM/unwind checks. Ordinary HTTP/native callbacks and product switching
remain separate integration requirements. No performance benefit is assumed before
ordinary product measurement; the metadata growth invariant is a design requirement.

### Mature implementation references for typed calls

[Go runtime funcval](https://go.dev/src/runtime/runtime2.go) stores a function
entry followed by function-specific data; its saved goroutine context is traced
as a live root. VJ adopts code/environment separation and explicit retained
capture roots, using admitted code identities and managed typed captures instead
of native pointers or Go's ABI. Lookup and invocation authentication have costs
that must be measured; the source is not evidence of VJ performance parity.

[LLVM function types and call instructions](https://llvm.org/docs/LangRef.html#call-instruction)
separate return/formal types, the selected function operand and actual arguments.
VJ's inference is to freeze caller and callee maps independently rather than
materialize every possible caller/target pairing. VJ retains checked identities
and invocation ownership; LLVM's unchecked native call behavior is not copied.
These references support design separation, not a measured startup gain.

### Indirect call execution and invocation authentication evidence

The component session now dispatches direct and indirect synchronous/asynchronous
calls through the same target/caller maps and existing call/Task lifetimes. It
installs full typed value captures or the original shared cells after parameter
transfer, before callee activation. A captured-code activation requires installed
captures. Generic native result/effect completion cannot acknowledge an indirect
language invocation. Resolution validates canonical callable identity against the
exact bound program/reference/root owners; mutable selection access is thread and
phase guarded.

Review identified two invocation-owner defects in the first passing revision.
Equal target/layout/signature was insufficient to authenticate capture installation:
another caller could provide a different closure for an issued callee. A Prepared
zero-argument async frame could also be reclaimed because its inline flags were
still zero. The receiver now carries an exclusive prepared-spawn identity. Admission
rejects existing prepared/active owners, installation checks exact call/spawn object,
issuer, caller/callee, frozen site/target and invocation epoch, and retirement or
Task publication clears the prepared identity. Prepared ownership is established
before parameter transfer so failed preparation can cancel safely.

Final `../plan/evidence/component-indirect-call-1791548743131540000/` passes nine
commands: warning-as-error ASan/UBSan and actual TSan compile/run, Release CMake
build and twenty-one selected CTest cases. Full-record parameters/shared mutation
and immutable snapshots are validated through actual admitted session calls.
A factory returns an async closure, retires its frame, and the closure later
suspends on real native filesystem completion while retaining its captured record.
Repeated drives, retained results after session destruction, native path failure
and selected allocation failures exercise cleanup. Zero-parameter adversarial
fixtures give two callers the same target/site and equal first epoch numbers but
distinct closures; swapped/unissued/duplicate installations and Prepared reuse by
another spawn or generic synchronous call are rejected. Typed native completion
cannot bypass the pending indirect invocation.

The initial passing revision is retained but not accepted after review found those
defects. A subsequent compile failure records a missing ComponentSpawn forward
declaration, repaired at its header owner. C++ review approves the ownership and
adversarial coverage repairs without running commands independently. Per-revision
primary pins stayed unchanged; complete transitive build-input closure is not
authenticated. Source archive restoration, generated identities and compressed
full inventories were verified before retiring 136,535,189 generated bytes across
three revisions, including failed and rejected evidence.

This establishes component direct/indirect capture execution and selected lifetimes.
Native callable values/callback dispatch, broader native hosts and ordinary source/
artifact facade replacement remain incomplete. No ordinary product was rebuilt,
no startup/runtime metric was measured, and no Node-class acceptance or overall
root-cause/performance gain is inferred from these component results.

## Immutable native callable values and typed indirect host dispatch

Native callable values use a tagged namespace disjoint from direct code indices
and managed closure identities. The payload contains the compiler host declaration
ordinal; its module and canonical signature come from the immutable admitted host
catalogue and official contract, not caller-provided packed module bits. Validation
requires exact logical reference ownership and admitted signature. Such callables
are immutable code leaves with no heap allocation or captured environment. An
unsupported admitted host can be represented, but invocation fails explicitly until
its typed handler exists; there is no boxed or legacy execution fallback.

Indirect resolution authenticates the current function operand, then selects a
native-call completion boundary. The typed host owner uses the selected identity
and the original frozen argument/result ranges. Direct and indirect host calls share
one handler implementation, native admission, Task/byte leases and completion path.
Allocation/Task pressure checks use the resolved handler's actual effects before
execution. Function-value construction must not start native workers. The selection
is phase/thread guarded and must still match its function operand when consumed.

Acceptance covers a native function passed as a typed parameter to an ordinary
language function, JSON results and real filesystem Tasks through indirect calls,
repeated drives/GC, retained code leaves after session destruction, malformed or
wrong-shape identities, stale/mutated selection, static imported-body admission,
unsupported hosts and selected OOM/native failure cleanup. Outbound native-to-VJ
callback registration/invocation remains a separate lifecycle owner and is not
accepted merely by first-class native function support. Ordinary facade and whole
performance acceptance remain open.

### Structural indirect admission ownership correction

Validation uncovered an incorrect dependency on the language-function catalogue:
structural admission scanned every candidate for each indirect call and required a
matching scalar arity/result/argument combination, unless a legacy completion field
was set. A native function or a function-valued parameter need not have any language
function with that signature. An unrelated matching function also cannot prove the
actual target is safe. The scan is removed at structural admission; operand and
argument bounds/storage checks remain. Complete owned-program function-type flow
still verifies exact canonical parameters/results for every body, and host admission
still checks known compiler contracts. The untyped scalar ABI retains its separate
runtime target checks and does not gain a full static-language acceptance claim.

Tests must include a correctly typed native/function-parameter call without a
compatible language target and reject wrong callable argument/result types through
the complete checked gate. The all-candidates loop is a source-level complexity
finding; it does not establish its fraction of current product startup time.

### Native callable and structural-admission evidence

Native function literals now publish immutable admitted declaration identities, and
resolved native indirect calls use the same typed JSON/filesystem handlers as direct
host calls. Session validators and code-leaf tracing authenticate the admitted host
catalogue. A phase/thread-checked selection must still match its current operand
before handler consumption. Heap/Task effects use the selected handler identity
without synthetic execution instructions or a legacy value adapter.

The first two failed acquisitions retain native-only indirect rejection at the
structural candidate scan. The structural owner was corrected as described above;
known constant host calls retain their required compiler completion metadata, while
typed function-valued parameters need no unrelated language-body candidate. Exact
argument/result negative cases still fail complete owned-program publication.

Final `../plan/evidence/component-native-callable-1791549938757208000/` passes nine
commands: warning-as-error ASan/UBSan and actual TSan compile/run, Release CMake
build and twenty-three selected CTest cases. The suite includes twenty-two component
cases plus the unchanged full legacy typed-slot interpreter test. Its shared C++
execution library is freshly built; this is not a fresh ordinary CLI product run.
Native JSON values pass through a language function's exact typed parameter and
produce the expected validation/parse/stringify results. Native filesystem indirect
Tasks observe real existing/absent paths under low-capacity repeated execution.
Retained native leaves remain valid after session disposal, malformed/wrong-shape
identities reject, unresolved/repeated completion rejects, and replacement by a
valid same-signature native function rejects stale selection before any handler.
Native path failure and selected OOM cover cleanup and nonfaulted-reuse boundaries.

C++ review approves callable encoding/ownership, stale-operand coverage and the
structural-owner correction without independently running commands. The initial
successful component revision remains separate evidence. Per-revision primary pins
stayed unchanged; complete transitive build-input closure is not authenticated.
Restored source archives, generated product/library identities and compressed full
inventories were verified before retiring 202,126,402 generated bytes across four
revisions, including failed acquisition records.

Outbound native-to-VJ callback lifetime/registration, remaining native hosts and
ordinary source/artifact facade replacement remain incomplete. The removed scalar
candidate scan was structurally multiplicative and caused legal-call rejection;
its contribution to ordinary startup time is still unmeasured. No new ordinary
startup/CPU/throughput/p95/RSS evidence or Node-class acceptance is claimed.

## Workload-required typed string integration

The fixed telemetry application requires byte length, scalar slicing, substring
search, comparison, lowercasing, trimming and splitting, in addition to JSON and
HTTP. Missing general string handlers block ordinary application migration before
callback execution can be meaningfully exercised. This work therefore fills the
string family, rather than introducing an unused standalone callback subsystem.
Environment/HTTP lifecycle and other instruction/host gaps remain open.

[The Rust str invariant](https://doc.rust-lang.org/std/primitive.str.html#invariant)
allows operations to assume published strings contain valid UTF-8. VJ adopts that
validation boundary, while retaining its scalar-indexed API instead of Rust's byte
indices. Typed heap strings store immutable bytes and scalar count from one validated
publication pass. This metadata is part of the value representation, not a workload
cache. It adds one count field; no whole-product memory benefit is assumed.

A heap-issued immutable string view carries this invariant and count. Byte/scalar
length is constant-time; ASCII scalar offsets equal byte offsets by the value's
metadata. Non-ASCII slicing scans scalar boundaries once to the requested end,
without revalidating the full input. Search returns scalar positions, and trim/case
reuse the established pure Unicode implementation. Empty-needle replacement and
empty-delimiter splitting preserve scalar boundaries, including embedded NUL.
Split stages child strings then a typed array with no collection inside the handler;
capacity/OOM fails without partial result publication. Inputs stay rooted through
all result allocations. All direct/native-value calls use the same typed handler.

The legacy runtime validates input and performs whole-string counting at both slice
bounds. This is a source-level repeated-work finding, not a measured explanation of
the full CPU gap. Correctness gates cover ASCII/non-ASCII/scalar boundaries, Unicode
case/space behavior, invalid published bytes, stale/foreign handles, empty needles,
all integer bounds, split GC/capacity and selected OOM. Normal session execution and
existing owner regressions are required; microbenchmarks establish no product gain.

### String implementation and accepted evidence

`ComponentString` handles the runtime comparison/concatenation operations and the
complete declared String host family. The executor checks admitted argument/result
shapes and shares the same handler for direct and native-indirect calls. Private
outputs authenticate the exact layout, reference authority, result shape and root
registry. No collection occurs inside the handler; partial split allocations stay
unpublished and reclaimable. Unicode transformations have one shared CMake owner,
used by component and existing paths. Existing product String handlers are unchanged.

[The final String acquisition](../plan/evidence/component-string-1791551607073691000/README.md)
records the broad twenty-four-case implementation regression and later enhanced
String test generation separately. Both run ASan/UBSan and actual TSan. Failure
publication, same-construction retry, exact admitted split results and stale/foreign
reference rejection are covered. Review approves the source; generated experiment
products are retired after authenticated archival. No ordinary CLI or performance
acceptance follows from these component tests.

## Native event invocation ownership

The fixed HTTP application requires native-to-language calls. This is an execution
Runtime boundary, not a new language feature or a benchmark-only dispatcher. A
native declaration binding retains one exact admitted callable and root domain.
Each request owns a fresh typed activation, parameter publication, captured
environment, suspension lifetime and body completion. No synthetic caller frame,
boxed argument vector or recursive session run is introduced.

[libuv's event-loop design](https://docs.libuv.org/en/v1.x/design.html) separates
long-lived handles from individual requests and runs network callbacks on the
loop's owner thread. VJ adopts that lifecycle separation with typed invocation
owners; asynchronous VJ bodies may suspend in the shared scheduler. Native
producers submit bytes/events only. They do not mutate VJ frames or resume code
on workers. This is a design inference; using uSockets transport does not imply
libuv or Node performance equivalence.

An immutable declaration binding validates exact program/signature/arena before
retaining a direct function or closure. Invocation admission verifies complete
argument shapes and registry ownership before private parameter publication.
The callee is unavailable to generic calls, spawns or activation creation while
prepared. Capture installation requires the exact invocation proof and uses the
same installation mechanism as ordinary language calls. Activation is issued
once. A returned body is authenticated against the exact token and code, then
its full completion is rooted before retiring the callee. Failed completion
publication leaves the returned callee intact for retry. Cancellation retires
children before parameters/captures; scheduler waits must retire before invocation
cancellation. Bindings and completed outputs remain roots only while retained.

The migration order is: typed event invocation and ownership gates; persistent
scheduler admission/pump; typed HTTP configuration/request/response codecs and
transport/lifecycle; ordinary product cutover; equivalent correctness and
performance evidence. These components are intermediate work, not acceptance.
Tests must cover aggregate parameters/results, captured handlers after source
frame retirement, exact issuer proof, premature/duplicate activation, malformed
arguments, pending/returned cancellation, GC and allocation-failure publication.
HTTP backpressure, abort, drain and signal shutdown need real transport gates.

### Native invocation implementation and evidence

`ComponentCallbackInvocation` implements the declaration root, fresh callee
admission, prepared-entry latch, exact capture installer, one-shot start, returned
body authentication, rooted completion and child-first cancellation. General
`ValueConstruction::borrow` verifies completeness and keeps private roots during
noncollecting component publication; no boxed argument adapter is introduced.
Ordinary and native-event calls use one capture installer after their respective
issuer proofs. Returned/Cancelled owners release their original handler binding.

[Final invocation evidence](../plan/evidence/component-callback-1791552727874252000/README.md)
separates the twenty-five-case broad implementation regression and enhanced test
generation. Both run ASan/UBSan and actual TSan. Captured bodies execute after
source-frame destruction, await actual filesystem operations, and retain full
records through GC. Partial capture failure, completion retry, typed child
cancellation and handler reclamation with retained completion owners are gated.
Source review approves; verified archival precedes generated-storage retirement.
Persistent scheduler admission and actual HTTP lifecycle are not implemented by
this component and remain required before ordinary product acceptance.

## Persistent bounded session scheduling

The old component runner owns jobs/readiness in a local blocking `execute` loop,
which cannot accept a request from an independently driven transport without
recursive execution or a second scheduler. Replace that owner with persistent
session jobs, sleepers, one FIFO run queue, and retained native-event completions.
The blocking `run` entry becomes a driver of the same bounded nonblocking poll.
No alternate callback interpreter or synthetic caller is introduced.

[Tokio cooperative scheduling](https://docs.rs/tokio/latest/tokio/task/coop/index.html)
bounds work before yielding to prevent ready tasks from starving other tasks and
resources. VJ keeps its instruction quantum per job and bounds jobs per poll; this
is a fairness policy, not a timing or Node-parity claim. The event-loop owner may
submit native events between polls and drive the same queue on readiness. Native
workers still publish native bytes only.

The session owns root execution, direct/indirect children and callback invocations
in one registry. Poll returns Runnable, Waiting or Finished without waiting for
native I/O. Await tokens retain exactly one sleeping job; cancellation removes its
notification before child-first stack/invocation retirement. Callback IDs carry
the logical arena plus a monotonic session sequence so foreign/stale/source-job
cancellation cannot target another event. Pending and undelivered callback results
share one bounded admission capacity. Rejections before publication leave existing
jobs usable; kernel failure or exception closes producers and clears active work.
Completed event output stays rooted until explicitly consumed or session close.

Declaration binding/private input construction are nonexecuting owner-thread
operations; admission cannot run source. Poll/start/close reject reentry. Starting
another product round requires no active work or undelivered event results. Current
initializer ordering and detached-native draining are preserved by the stage
owner; initializers run only once per session. Product code/closure/type authority
is checked before an externally prepared invocation is queued.

Acceptance requires real queued synchronous/asynchronous record callbacks, shared
source calls and native await, multiple in-flight events, exact completion routing,
prepared/queued/awaited cancellation, foreign/stale tickets, capacity recovery,
retained results, reentry/wrong-thread rejection and fault/OOM cleanup. Existing
component session regressions must pass. HTTP transport and ordinary CLI acceptance
remain later integration gates; this refactor establishes no performance result.

### Persistent session implementation and reviewed corrections

`ComponentExecutionSession` replaces local blocking execution owners with retained
jobs, readiness, a FIFO run queue and bounded callback completions. Start/poll/
result and blocking run use one kernel. Native callback admission accepts Active
or Ready sessions only after initialization; Ready event admission resumes the
existing session without re-running entry. Explicit start remains a separate
product-round operation. IDs authenticate arena and monotonic sequence. Private
input construction and native strings/bytes are nonexecuting publication APIs.

Review rejected the first passing version because it admitted events between
initializers and required entry re-execution for subsequent batches. Corrected
owner checks and multi-initializer/counter tests distinguish both behaviors.
[Accepted event-session evidence](../plan/evidence/component-event-session-1791554271857114000/README.md)
separates the twenty-six-case broad regression and enhanced test generation, both
with ASan/UBSan and actual TSan. Source review approves. Admission OOM recovery,
undelivered-output capacity, valid-phase foreign-owner rejection, retained outputs
and real FIFO cancellation/physical cleanup are gated. HTTP/ordinary product and
new performance evidence remain pending. Verified archives precede generated
storage retirement; rejected evidence is preserved.

## Typed HTTP value publication

The fixed application requires full Request, Response, Header, MultipartPart and
ServerConfig contracts. Select compiler-admitted nominal anchors and freeze their
field/component offsets once. A shape match alone never grants nominal authority.
Publish records inline and nested arrays as packed typed elements, with no
ValueStore construction/read adapter. Configuration/response inspection accepts
only complete values from the same canonical shape/reference/root registry.

[Node raw headers](https://nodejs.org/api/http.html#messagerawheaders) retain field
order and duplicates. VJ preserves that observable data in Header arrays. Raw
body Bytes remain distinct from body text, whose replacement decoder follows
[the UTF-8 decoder](https://encoding.spec.whatwg.org/#utf-8-decoder). Protocol
decoding/multipart framing are pure mechanisms shared by existing and replacement
paths after separating them from the old value-binding owner. Rust Hyper's
[body abstraction](https://docs.rs/hyper/latest/hyper/body/index.html) separates
body buffers from execution; VJ retains its fully buffered public contract and
lets the request activation own the typed graph through suspension. This is an
architectural adaptation, not a claim of Hyper/Node equivalence or performance.

Request publication is noncollecting. Stage full component words, validate Strings
at heap publication, then write the complete private output once. A failure leaves
no partial record visible; unreachable intermediates are tracing garbage. Multipart
parts/error are mutually exclusive, absent and present-empty Strings stay distinct,
and binary data never passes through String. Heap capacity/array-size gates apply
before element staging. Native output copies own transport strings while the typed
source remains rooted; allocation/validation failure returns no partial response.
Configuration validation precedes listener effects.

Tests must cover permuted nominal fields, full request/response/config publication,
binary/NUL/malformed UTF-8, duplicate headers, multipart optional states/error,
wrong nominal/domain/stale references, collection, capacity/OOM and queued async
HTTP-shaped record calls. Existing protocol/value binding regressions must remain
valid after the pure-decoder ownership extraction. Actual sockets, abort/drain/
backpressure, signals and ordinary CLI integration remain required.

### Typed HTTP boundary acceptance

The value/callback boundary is implemented and reviewed; socket/product cutover is
not. Optional layout authority is shared with aggregate execution and frozen at
codec binding, covering Nullable<String> and both Null/String union orders. The
pure request decoder extraction preserves the previous protocol behavior.

[The acquisition](../plan/evidence/component-http-values-1791556136876386000/README.md)
records ASan/UBSan, TSan and 39 selected CTest cases including unchanged typed-slot
execution and existing HTTP lifecycle/protocol regression tests. Those old socket
tests protect the decoder extraction; they do not prove replacement socket service
integration. Eighty-six primary pins are authenticated, with partial input-closure
provenance. Failed compile logs remain retained; both generated directories were
verified and retired (114,944,953 bytes). Ordinary CLI metrics remain unknown.

## Typed HTTP transport and completion-loop design

A single owner thread drives HttpTransport and bounded ComponentExecutionSession
polls. Transport callbacks publish typed inputs and exact event IDs; no callback
recursively runs language code. Two indexes route wire IDs and session event IDs.
Session construction/callback roots remain authoritative across suspension; no
per-pump boxed root vector is rebuilt. Native response bytes are copied before
retiring the invocation. A retained loop-work lease spans active service shutdown.

The completion queue, not wake count, owns native truth. Following
[libuv async wakeups](https://docs.libuv.org/en/v1.x/async.html), workers signal an
allocation-free native wake after publication; the owner drains all stored results.
A retained wake target contains only native synchronization and loop access, never
Task/frame/collector objects. Disconnect synchronizes with in-flight notifications;
physical worker join precedes final loop destruction. No timer polling is required.

Stop admission and output-drain are separate phases, consistent with the lifecycle
separation documented by [Node HTTP](https://nodejs.org/api/http.html#serverclosecallback).
Peer abort cancels the exact queued callback; pending filesystem work retains its
independent ownership until acknowledgement. Graceful drain completes only after
admitted callback results and corked transport output drain. Hard close cancels
requests but retains native work liveness until physical completion. Destruction
closes and joins the execution before disconnecting/unwatching native notifications.
Failure closes transport and retires exact mappings; pending ownership is not lost.

The Runtime owns this integration, with no syntax/standard-library expansion.
This adds two bounded-by-session routing indexes and one registered native wake
source. Validate real loopback requests, duplicates/binary bodies, async callbacks,
peer abort, multi-turn yielding, bind failure, drain/output and destruction under
sanitizers before wiring the ordinary product host. Socket component acceptance is
not an ordinary CLI benchmark or performance result. Source HttpServe/Task lifecycle
and signals must use this owner at product cutover, not an alternate benchmark lane.

### Typed HTTP transport acceptance

The typed socket service and native wake owner are implemented and source-reviewed.
An exact session-issued sink lease rejects competing consumers and unrelated event
publication; it cannot be replaced by a raw watch key. Completed outputs have an
explicit discard lifecycle distinct from cancelling a live activation. Fallible
response inspection occurs after popped routing retirement. Wake installation
checks already queued native results under the publication mutex, then notifies
outside it, preventing a late-registration lost wake.

[Final evidence](../plan/evidence/component-http-service-1791557460948710000/README.md)
records 23 passing commands, fully instrumented ASan/UBSan and TSan network execution
and 40 selected CTest cases. FIFO tests retain the physical reader behind a latch;
owner inspection proves native work pending, and hard close remains Closing until
physical progress is allowed. Listener failure uses a fresh write-once config.
153 primary pins remain unchanged; input-closure provenance remains partial. Seven
terminal generations retire 416,808,173 verified generated bytes while retaining
failure/success logs, source archives and binary identities.

Source HttpServe external Task publication/settlement, signal lifecycle, remaining
host coverage and ordinary facade migration remain required. The current facade
still selects CheckedProgramSession; this component result proves no ordinary CLI
startup/CPU/throughput/p95/RSS improvement or causal fraction.

### HTTP failure retirement acceptance

A native-loop watcher retaining an exception cannot finish while an open service
still holds its loop-work lease. The service now catches its own drive exception
and uses nonallocating fatal retirement: clear routing before abort callbacks,
abort/join execution without faulted-owner diagnostic queries, drop binding and
release loop work unconditionally. Session.abort cancels rooted work and joins
native producers; violation of internal owner invariants is fatal. Diagnostics
use pre-reserved bounded storage and do not decide resource retirement.

[Current evidence](../plan/evidence/component-http-service-1791558163087176000/README.md)
records 23 passing commands and 40 selected CTest cases with ASan/UBSan and TSan
socket executions. The continued-allocation-failure test remains armed until run
returns; FIFO bytes still drain and service/request ownership retires. The earlier
sanitizer-passing one-shot-only generation is explicitly rejected for this boundary.
All 153 pins remain stable. Nine terminal generations retire 598,482,300 verified
bytes while retaining rejected/failure/success evidence. No ordinary CLI switch,
startup improvement or runtime performance gain is established by these tests.

## Source HTTP service Task design

The admitted HttpServe host must publish the same canonical Task<void> used by
source await. One session-issued service Task lease roots that Task, holds its
resolver, and tracks pending external execution work. The native service retains
that lease until safe shutdown; workers never receive it. Task allocation and
private result publication precede listener side effects. Failure cancels the
private lease; no orphan Task is left visible. Task pressure uses the existing
joint collector, not a boxed external scheduler or compatibility adapter.

The exclusive callback sink owns the single installed HTTP host callback. Its
lease removes the callback before destruction, preventing a dangling service
capture. Direct and admitted native-indirect HttpServe calls route through the
same owner; other hosts retain their existing exact catalogue handlers. This adds
no alternate interpreter. Canonical config/callable/result shapes are authenticated
at the activation boundary before listener creation.

Source execution waits when native or service work is pending. Graceful/hard
shutdown first drains/cancels callbacks and physical native work/output, then
fulfills the service Task and wakes source. The loop remains alive until resumed
source cleanup and its newly submitted native work finish. Waiting for the whole
source job before settling its awaited service Task would create a dependency
cycle, so settlement and final loop release are distinct transitions. Fatal
shutdown cancels the service lease before nonallocating session abort.

This is a Runtime host/lifecycle integration for backend services and automation;
no syntax or standard-library signature changes. Acceptance requires actual source
host/await and post-service native cleanup with real sockets, direct/indirect
routing, listen failure, GC/task pressure, cancellation and allocation failure.
Ordinary facade migration, signal handling and measured product performance remain
separate unfulfilled requirements.

### Source service Task and initialization acceptance

The typed replacement now connects source HttpServe to its canonical Task<void>,
for direct and admitted native-indirect calls. A private result/rooted resolver
lease precedes listener effects. Source awaits settlement and may submit further
native cleanup; the loop remains alive until that work ends. This adapts the
closure-completion separation documented by [Node asynchronous disposal](https://nodejs.org/api/http.html#serversymbolasyncdispose)
to VJ's own Task model rather than adopting Node's language/type semantics.

Completed synchronous Void initializers advance despite long-lived service work.
An initializer that starts a service need not await it; the lease alone keeps the
Task rooted through joint GC. Actual waiting language jobs still block completion.
Native inputs are bounded/deferred until initialization finishes, preserving the
existing prohibition on premature language callbacks. Deferred abort/close/failure
and bounded publication use the same service owner, without a second interpreter.

[Enhanced evidence](../plan/evidence/component-source-http-1791559880745356000/README.md)
records fully instrumented ASan/UBSan and TSan source socket tests. The broad parent
records 23 passing commands and 40 selected CTest cases; the enhanced generation
records 20 commands and differs only in the two test/fixture pins. All 154 pins stay
stable during each acquisition. Direct/indirect entry returns 42 after service await
and filesystem cleanup. An initializer service defers a real request, completes
later initialization and survives 24 requests/GC; main returns 1,000,000. Source
occupied-port failure and 80 startup allocation budgets pass. Review approves.
Input-closure provenance remains partial. Seven terminal generations retire
352,908,304 verified bytes with failures and provenance independently retained.

Remaining hosts, signals and ordinary facade migration remain work. The facade
still selects CheckedProgramSession; no ordinary CLI benchmark or startup/runtime
performance gain is established by these component/source lifecycle gates.

## Typed process-environment host design

The representative service reads its port through EnvironmentGet. Bind all four
existing environment operations from the admitted exact catalogue, including Void
publication and either admitted Nullable/String union layout. A runtime-owned
native string table captures process values once at execution admission; mutation
stays confined to that execution. Node's [Worker environment copies](https://nodejs.org/api/process.html#processenv)
provide a comparable isolation mechanism. VJ retains its explicit UTF-8 and scoped
mutation contract, not Node's main-thread process mutation or implicit coercions.

Extract pure native capture/validation from the boxed owner and share it with the
typed owner. Do not adapt through ValueStore. Materialize only requested values
into the typed heap, with complete private output publication and no collection
inside the host boundary. Heterogeneous native lookup avoids copying each key.
Missing Get returns empty String; Lookup distinguishes absence from present empty.
Set stages key/value allocations before commit; Remove publishes its private Bool
before erase. Mutation cannot precede a fallible output construction.

This Runtime owner benefits backend configuration and automation isolation, adds
no syntax/API and keeps the std.env package surface intact. Verify four operations,
all admitted optional representations, invalid names/values, isolated snapshots,
process capture, foreign/stale domains, GC, allocation failure and actual direct/
indirect source calls. Void results have no SSA value slot; authenticate that
boundary without indexing UINT32_MAX. Product facade/signal integration and actual
ordinary performance verification remain required.

### Typed environment acceptance

The runtime-owned native snapshot/table and all four admitted environment hosts
are implemented. Pure process capture and validators are shared after extraction
from the boxed owner. Requested values publish into canonical typed constructions;
mutations remain execution-scoped. Void effects use complete_effect rather than
reading/committing a nonexistent SSA result slot. Native-indirect Set shares that
same authenticated effect owner.

[Enhanced evidence](../plan/evidence/component-process-environment-1791560999556394000/README.md)
records ASan/UBSan and TSan for missing/empty values, all optional representations,
source direct/indirect calls, scoped mutation, GC and insertion/replacement OOM
preservation. The broad generation records 23 passing commands and 42 selected
CTest cases; the enhanced generation records 20 commands with only its test pin
changed. All 159 pins stay stable. Source review approves. Full input-closure
provenance remains partial. Five terminal generations retire 276,687,215 verified
bytes while preserving failed/accepted source and command evidence.

EnvironmentGet no longer blocks typed execution of the representative application's
port configuration. Remaining signals/process lifecycle, representative-app source
acceptance and ordinary facade migration still precede product parity claims.
No startup/CPU/throughput/p95/RSS improvement is measured in this acquisition.

## Typed source process-shutdown integration

Proposal: share the native ProcessShutdown owner, without sharing boxed execution.
Standalone source driving explicitly opts into process-global SIGINT/SIGTERM
ownership; embedded driving remains opt-out. Signal delivery only notifies the
loop. On its owner thread, Open transitions to Draining, retaining accepted
requests, physical native operations and output until the source service Task
settles. Source cleanup continues before final loop release. A request before
listener publication fails explicitly, aborts execution and releases keepalive
without opening a listener. Repeated requests during drain are idempotent; reader failure is fatal.

The scoped signal owner must retire before the loop/service, joining its reader
and restoring previous signal handlers. Registration failure precedes source
effects and must leave the execution New. Failure after source start uses the
existing nonallocating service/session failure owner. This follows the
[libuv per-loop signal callback boundary](https://docs.libuv.org/en/v1.x/signal.html),
while retaining VJ's own service Task and native loop. No polling timer, alternate
execution selector, or benchmark-only path is introduced. Verify real SIGINT and
SIGTERM, exact prior handler restoration, accepted response completion, and
post-service source cleanup under sanitizers before ordinary facade migration.

### Typed process-shutdown acceptance

The scoped native signal owner and contained loop-thread drain are implemented.
[Final evidence](../plan/evidence/component-process-shutdown-1791561603215528000/README.md)
records 20 passing ASan/UBSan and TSan compile/run commands and 160 stable primary
pins. Real SIGINT/SIGTERM, ownership rejection/retry, exact prior signal handlers/
flags/masks, repeated signals during proven pending-native drain, complete 1 MiB
responses and source cleanup result 42 pass. Source review approves. The first
sanitizer-passing generation remains rejected for uncontained drain exceptions.
Both generations retire 115,659,152 verified generated bytes while preserving
evidence. Full input-closure provenance remains partial; Windows signal support
is not implemented. The ordinary facade remains unchanged and full representative
source acceptance/product migration and performance qualification remain open.

## Full checked-source integration gate

Before ordinary facade retirement, run the fixed application's complete source
through CheckedSourceOwner, transitive semantic admission, checked lowering and
publication. Retire frontend owners before creating typed execution. A generic
frontend integration-test mode accepts a source filename; it does not select a
benchmark function, bypass checking, or retain frontend types during execution.
HTTP uses the same typed source service owner and standalone signal lifecycle.
Retain diagnostics at each boundary and validate real status, response headers
and body using the fixed workload contract. This test entry is correctness
evidence only; it must never enter startup/throughput/CPU parity scores. Ordinary
facade replacement and its existing submission/other-host contracts remain
separate requirements. Build it through the guarded root build so compiler and
Runtime inputs have their real owners, rather than adapting legacy ValueStore.

### Full application source acceptance

[Final evidence](../plan/evidence/component-full-source-1791562074345818000/README.md)
records a guarded root frontend build, all 26 fixed telemetry response contracts
through complete checked source and typed execution, SIGTERM completion with integer
main result 0, and the complete default C++ frontend regression. All 7,731 primary
pins remain stable; input-closure provenance is partial. Source review approves.
The first full-source acquisition's expanded regression failure remains retained:
its obsolete raw structural target-guessing assertion now checks actual native
dispatch rejection before host effects. Two terminal product generations retire
21,545,640 verified bytes. The generic integration entry requires HTTP/POSIX and
is excluded from performance scores. Ordinary facade migration, non-HTTP driving,
submission contracts and remaining Host coverage still precede product retirement.

## Shared typed execution-loop design

Extract the native wake target, bounded session polling, runnable wake scheduling,
keepalive and scoped standalone signal ownership from ComponentHttpService into
ComponentExecutionLoop. The loop borrows an execution and HostLoop on their common
owner thread; both outlive it. The retained wake target serializes disconnect with
producer notification, so no producer accesses a retired loop. Idle execution
state remains reusable; callers must settle/close active work before detaching the
driver. HTTP supplies only failure and shutdown callbacks, its authenticated sink,
wire routing, deferred publication and output drain. Register the driver before
the service, so a bounded kernel turn precedes service completion processing.

All execution progress goes through the same driver, including non-HTTP native
tasks. Retain native loop work while the session is active, wake only for runnable
work or actual native completion, and release on Ready or fatal retirement. The
service Task keeps source execution active through service shutdown and cleanup.
No timer polls for readiness, no source executes in transport callbacks, and no
boxed fallback is added. Preserve before-effects signal registration failure and
nonallocating failure cleanup. Signal callbacks delegate HTTP drain; non-service
interruption fails explicitly. This separates execution scheduling from resource
service completion, consistent with the libuv loop/callback boundary already
researched above. It changes Runtime ownership, not language syntax or Host ABI.

Accept real non-HTTP filesystem awaits and repeated drive, idle driver replacement,
HTTP source/manual callback lifecycle, pending-native signal drain, allocation
failure and sanitizer gates. Full checked source and ordinary facade migration
remain distinct gates; no performance gain is inferred from this extraction.

### Shared typed execution-loop acceptance

[Sanitizer and source evidence](../plan/evidence/component-execution-loop-1791562663696838000/README.md)
records one driver for HTTP/non-HTTP typed execution, exclusive private-issued
start/poll leases, active-work keepalive/wakeup, idle driver replacement and safe
HTTP factory rollback. Twenty-four ASan/UBSan/TSan commands pass with 161 stable
pins. A guarded root source generation has 7,733 stable pins: real filesystem
source returns 42, telemetry passes all 26 unchanged contracts and SIGTERM result
0, and the complete frontend regression passes. Source review approves. Failed
terminal-drive/factory/wakeup evidence remains retained. Three terminal generations
retire 148,218,550 verified generated bytes. Input closure remains partial.
Ordinary product/session-submission ownership and remaining Hosts are still work;
these integration gates make no ordinary product performance claim.

## Typed root submission design

Execute the published entry for the first root, including every ordered initializer
once. Later zero-argument direct functions use the same frozen catalogue and frame
factory without copying/rebinding executable tables or rerunning initializers.
Reject out-of-range functions, closure bodies, parameterized functions and module
initializers before mutating root/result/global state. DriverLease authentication
applies to selected-root start as it does to polling. The chosen root identity
is retained across initializer completion. Source execution failure faults the
session and retires work; admission rejection leaves an idle session reusable.

This Runtime contract supports backend embedding and automation submission while
keeping initialization, function identity and failure boundaries explicit for
agents. It introduces no new source syntax or prepared execution lane. Tests must
prove initial-entry gating, an alternate selected root, retained global mutation,
initializer-once behavior, invalid-target preservation, driver authentication and
terminal execution failure. The public product facade/remaining Host coverage and
ordinary performance qualification are still separate requirements.

### Typed selected-root acceptance and Runtime coverage gap

[Evidence](../plan/evidence/component-root-submission-1791563224955920000/README.md)
records selected-root execution without executable-table rebinding, initialization
once, pre-mutation target validation and driver authentication. Twenty-eight
sanitizer compile/run commands pass, including alternate root/global/result
preservation and repeated native tasks. Guarded root source filesystem/result 42,
telemetry 26 contracts/main 0 and complete frontend regression pass. Review approves;
input closure remains partial. Two terminal generations retire 151,457,994 verified
bytes. A real fully checked clock.sleep source fails at the missing typed Host
handler, confirming a Runtime coverage gap. A lexical 91-contract inventory guides
follow-up but is not validated support percentage. Product facade and remaining
Host ownership remain incomplete; no new ordinary performance claim is made.

## Typed clock and deadline design

The checked clock.sleep source investigation reaches typed execution and fails at
its missing handler. Add all four existing clock contracts with exact admitted
Int or Task<void> shapes. Share only pure native clock reads with the old owner;
no ValueStore conversion or new stdlib signature. Unix readings use system_clock;
sleep deadlines use steady_clock, with negative and unrepresentable delays rejected
before publication.

Compare a worker per sleep, periodic readiness polling and an execution-owned
deadline heap. Select a bounded min-heap ordered by monotonic deadline/insertion
sequence: O(log n) insertion/removal and O(1) earliest-deadline lookup.
[Go runtime timers](https://go.dev/src/runtime/time.go) likewise maintain timer
heaps; [libuv timers](https://docs.libuv.org/en/v1.x/timer.html) expose one-shot
loop wakeups. Transfer the mechanisms, not Go's per-P concurrency or libuv's
repeating-timer semantics. Timer ownership remains entirely on the execution
thread, requiring no sleep worker or readiness-poll timer.

Each admitted timer privately owns a rooted Task<void>/resolver lease. Reserve heap
storage before publishing the Task; private outputs precede insertion. Drain only
due entries and retain a failing completion at the heap front until the existing
failure owner cancels it. Close cancels/detaches leases without allocation. A timer
counts as pending native work and keeps the execution loop alive until settlement.
The driver arms one native wakeup for the earliest absolute deadline, replacing
it only when that deadline changes; timer callbacks wake the regular kernel turn
rather than execute language code. Direct blocking session driving waits until
the deadline (or existing filesystem readiness), sharing settlement semantics.

Validate clock reads, direct/indirect sleep, zero/negative/overflow, ordering, bounded
capacity, GC rooting, cancellation, allocation failure, repeat drive, real checked
source and unchanged HTTP lifecycle. This Runtime owner benefits backend deadlines
and automation waits; timers are not language syntax or a benchmark shortcut.
Ordinary product migration and performance acceptance remain unfulfilled.

### Typed clock acceptance

[Evidence](../plan/evidence/component-clock-1791564698924913000/README.md) records
three pure clock reads and bounded monotonic Task<void> deadlines. Private rooted
publication, heap ordering, due fulfillment, cancellation and actual one-shot
armed-state rearming share the typed execution loop. Twenty-eight sanitizer
commands pass with 165 stable pins, including GC/OOM and genuine armed-driver
destruction. Complete checked clock source returns 42, closing its missing-handler
reproduction; filesystem/result 42, telemetry 26 contracts/main 0 and full frontend
regression pass with 7,737 stable root pins. Source review approves. Input closure
remains partial; prior compile/fixture failures remain retained without admission
relaxation. Six terminal generations retire 348,927,988 verified product bytes.
Ordinary facade/other Host ownership and product performance qualification remain
incomplete. No historical performance multiplier is updated by these gates.
