# HTTP response state across the async continuation boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## September 26 source-lane ownership finding

The VM continuation contract and implementation order are specified in
`docs/design/vj-async-http-vm-continuation-ownership-2026-09-26.md`.

The real VJBlog HTTP check, with `VJ_RUN_USE_ADJACENT_ARTIFACT=0` and
`VJ_RUN_CACHE=0`, reproduced a wrong `X-Request-ID` on `/health`. The client
sent `live-health-001`, while the response contained generated ID `req-4-0`.
The native listener observed four request headers and read `live-health-001`
at ingress. The async route frame also had four headers and read the same ID.
The transport parser and frame preparation therefore preserved this header.

The planned async route enters `vj_vm_invoke_async_http_frame_entry_impl`.
That boundary currently discards its `request_value` and `response_value`
arguments and constructs direct frame capabilities for the VM call. A direct
capability is valid only during the owner turn. The handler can suspend and
resume after that turn. The observed wrong ID is consistent with this
lifetime mismatch; the complete path from the resumed handler's field access
to terminal header emission still needs direct tracing before assigning the
specific failing read.

An experiment cloned the native request frame, created native lazy Request
and Response objects, and passed those objects to the VM async call. The
handler then failed after `await` with `Cannot get field from non-object` and
the process terminated with a bus error. Retaining the cloned Request in the
native response lifetime did not resolve the failure. This experiment was
removed. It shows that native lifetime roots alone do not establish a valid
VM continuation root; it does not establish which field or object was lost.

The next design step is to specify the VM continuation value contract before
another implementation attempt. The Request and Response supplied to an
async function must be VM-visible, traced across suspension, linked to one
transport owner, and released after settlement or cancellation. The boundary
must validate those properties before invoking the handler. A direct frame
may be used only by code guaranteed to finish in the current owner turn.
The acceptance check is the unchanged real HTTP source path, followed by the
validated artifact path, including request ID, application headers, status,
body, error, and shutdown behavior. No benchmark result is eligible yet.

## Architecture decision: one response state per request

The real `/health` contract still fails on the ordinary `vj run` path:
HTTP 200, the JSON body, request ID, and cache policy are present, while
`X-Content-Type-Options: nosniff` is absent. The September 26 rerun stopped
at that exact assertion. No throughput comparison is valid until this
contract passes.

The response state must have one authoritative owner from dispatch through
commit. A request-owned `ResponseState` contains the transport identity,
status, a case-insensitive ordered header table, locals, stable request
reference, HEAD policy, terminal state, and the owner-loop commit target.
The synchronous frame capability is a borrowed view of this state. The
public `Response` is a GC-traced projection of the same state. Crossing an
`await` changes lifetime ownership, not the meaning or location of headers.
It retains or promotes the state before the stack frame ends and releases it
exactly once after commit, rejection, cancellation, or shutdown.

Header transitions have replace semantics by case-insensitive name; explicit
append is a separate operation. Application defaults are applied once when
the state is created. Middleware and handler transitions update the same
logical response version. The terminal adds transport policy once and
commits the resulting snapshot exactly once. Invalid header bytes and
ownership mismatches fail before publication. Public `setHeader` and
`setLocal` may preserve immutable VJ values by creating a new state version,
but the old version cannot silently become a separate transport owner.

The VM poll path currently stores its sink in a stack-scoped
`VmHttpExecutionContext`; its direct response cannot be retained after that
scope. Its promotion must allocate an owned state and transfer the current
sink status, default header block, header mutations, locals, and request
root while the frame is live. The integrated native listener already has
`NativeIntegratedResponseLifetime`; it can retain that lifetime, but its
public object and direct sink must still read and update the same logical
state. Both paths publish the promoted value only after every owned byte
buffer and GC root is valid. All state transitions and transport commits run
on the owning event loop; workers return completion data only.

This replaces the split-state contract where `stableAsyncResponse` calls
`responseReset` and then copies null projections of `headers` and `locals`.
The public framework calls one promotion operation for both async dispatch
sites and treats failure as an explicit dispatch failure. The VM/native
boundary resolves `Request` and `Response` from validated defining-module
identities, not from a process-wide display-name lookup. Admission binds
those identities before a response object can be published.

The migration gate is: preserve source-level response semantics; validate
borrowed, promoted, and already owned inputs; remove the reset/copy handoff;
prove success, error, rejection, cancellation, HEAD, header override, and
shutdown behavior through real HTTP requests in VM and native lanes; then
repeat the equivalent Node/VJ benchmark on ordinary launch commands.
This design adapts Node's queued-header replacement and send boundary
([Node HTTP API](https://nodejs.org/api/http.html#outgoingmessagesetheadername-value))
while keeping VJ's explicit value and lifetime contracts. It pays one
promotion cost only when a response actually escapes the synchronous frame.

## Observed failure

The ordinary `vj run vjblog/api.vj` listener returns a valid `/health` JSON
body and request ID but omits the configured security headers. The application
builder and dispatcher hold the expected 174-byte default header block. The
VM response-frame constructor receives and stores all 174 bytes.

`/health` is an async route. `stableAsyncResponse` constructs a response with
application default headers and then assigns `res.statusCode`, `res.headers`,
and `res.locals` from the direct response capability. The direct capability
does not expose headers or locals as ordinary object fields: its VM field
accessor returns null for those fields. The assignment therefore discards the
defaults and forces the response into an eager aggregate.

The API JSON terminal then rejects that aggregate because it has runtime type
ID 22, while the VM's cached `http_response_type_id` is 194. The first
descriptor is `Response` under the linked entry module `vjblog/api.vj`; the
second is `Response` under an installed `express/app.vj` module. Their
artifact identities differ. The eager aggregate has six fields but no VM
lazy-response sidecar, and its headers field is not an object. Source-level
fallback still commits a response, losing the application default headers.

These observations came from temporary diagnostics in a ReleaseFast build and
a real HTTP request. The diagnostics were removed after capture. The result
does not prove that type identity or headers are a material share of the
throughput gap; it proves a correctness and workload-equivalence failure.

The current isolated ReleaseFast product binary reproduced the failure again
through `vjblog/tests/integration/test_public_api_http.sh` on September 26:
`GET /health` returned HTTP 200, the expected JSON body and request ID, but
the real response lacked `X-Content-Type-Options: nosniff`. The check stopped
at that required header. This is a present ordinary-path failure, not a
performance inference.

A later run of that same real HTTP test on the restored ReleaseFast build
again returned HTTP 200 with the expected health body and echoed request ID,
then failed at the missing `X-Content-Type-Options: nosniff` header. The
ordinary selector took `source-entry+dependency-image`; parse, semantic, IR,
and bytecode phases were visible. This keeps response correctness as the
current benchmark gate. The current VJ health source calls `fs.isDir` once
for each of four directories, matching the four Node `statSync` directory
checks at source level. The earlier paired throughput runs predate that VJ
change; a source inspection alone does not prove syscall or full workload
equivalence, so those ratios remain diagnostic.

A fresh ordinary source-path run of the same integration script on September
26 confirmed the boundary after the artifact and object-opcode changes. The
response contained `Content-Type: application/json`, the echoed
`X-Request-ID`, and `Cache-Control: no-store, max-age=0, must-revalidate`, but
still omitted `X-Content-Type-Options: nosniff`. The process reported source
parse, semantic analysis, IR and bytecode generation, then served the route
through the VM listener. This result does not isolate the cost of any startup
phase and cannot be used as an equivalent VJ-versus-Node throughput result.

## Root-cause boundary

The direct response capability stores status in `VjHttpResponseSink` and the
application default header block in `VmHttpExecutionContext`. Its ordinary
field projection intentionally returns null for headers and locals. The
framework currently treats that projection as a complete public `Response`
when creating an async continuation. This is an ownership and representation
error at the sync-to-async boundary: copying public fields cannot transfer
state that only exists in the owner-local capability.

The VM listener constructs `VmHttpExecutionContext frame_context` on the
request-poll stack and runs Promise checkpoints before leaving that scope.
The direct capability decoder accepts its pointer only while it matches the
active frame or the current task sink. Both active-frame pointers are cleared
when `VmHttpExecutionCapabilityScope` ends; the stack context is then
destroyed. Returning the direct response unchanged from
`stableAsyncResponse` would therefore make a later continuation hold a dead
capability. Any design that retains the sink must transfer it to an owned
request lifetime and install that lifetime as the task sink during every
continuation, including rejection and cancellation. The alternative is to
promote its complete logical state into owned storage before the stack scope exits.
The direct response handle points into its `VjHttpResponseSink`. The existing
`stableAsyncResponse` calls `responseReset`, creates a second response, then
copies `statusCode`, `headers`, and `locals` from the direct capability. The
direct field projection does not contain the owner-local header block, and
the reset clears transport response state. The native integrated listener
already has a distinct managed response token owned by
`NativeIntegratedResponseLifetime`; its direct capability still cannot be
treated as a managed token. A correct promotion primitive must accept each
representation through its actual owner and publish an owned continuation
value only after status, effective headers, locals, request identity, HEAD
policy, and exactly-once commit ownership have transferred. It must not
retain the VM stack context or guess those values from null public fields.

### Async response handoff contract

`stableAsyncResponse` currently calls
`responseModelCreateResponseForRequestWithHeaders`, which itself calls
`net.responseReset`, before copying fields from the incoming response. An
async handoff must not reset an already active response. It must consume the
borrowed response while its owner scope is valid and produce one continuation
owned response state containing transport identity, current status, the
ordered application and middleware header transitions, locals, and the stable
request projection. The direct capability is a borrowed view, never an
ordinary six-field object. Access to a missing public field must not be
interpreted as an instruction to erase owner-local state.

The handoff operation belongs at the runtime response boundary and has a
single result: a managed `Response` whose fields and native sidecar represent
the same values. It either completes the full transfer or reports failure;
partial copying and a second `responseReset` are forbidden. The response
sink remains the exactly-once commit and cancellation owner. A Promise job
retains that owner only for its lifetime and releases it on fulfillment,
rejection, cancellation, or shutdown. The managed continuation state retains
only GC-traced values or owned byte strings; it cannot contain a pointer to
the listener stack frame or a borrowed header slice. Subsequent immutable
header/status operations replace the managed state, while the sink commits
the final result once on its owning event loop.

The VM and native backends must implement the same handoff contract. A direct
capability, an owner-local lazy Response, and an already managed Response each
enter through the same public operation; the runtime may optimize their
representations internally but may not change observable headers, locals,
status, request identity, or failure behavior. The public Express layer calls
the handoff once at the async boundary and does not reconstruct a Response by
reading selected fields. The implementation must define the header merge rule
for duplicate names and middleware overrides before it changes code; append
order alone is insufficient when one header replaces another.

Node's documented `OutgoingMessage.setHeader` replaces an existing queued
value for the same header name and uses a string array for intentional
multi-value headers. VJ's handoff should preserve the equivalent public
`setHeader` transition: compare names without case, let the latest explicit
middleware/handler value replace an application default, and represent
intentional repeated values explicitly rather than relying on duplicate raw
lines. Transport-only headers such as the request ID remain owned by the
terminal policy. The runtime must snapshot the effective header state once;
it must not append defaults a second time after promotion. See the
[Node HTTP API](https://nodejs.org/api/http.html#outgoingmessagesetheadername-value).

The reset is a concrete state mutation, not merely redundant construction:
the VM implementation erases response state, headers, body, status, and
middleware error records for the connection, while the native implementation
clears the worker response slot. The async boundary therefore needs a
`promoteResponseForAsync` operation that accepts the current response and the
stable request, transfers the effective state exactly once, and does not call
`responseReset`. Reusing the existing `responseFrameWithRequestContext` name
would obscure its current contract: it rejects direct capabilities and only
rebinds an already managed lazy frame. Promotion should be a separate public
operation with one documented ownership transition.

Acceptance requires source and linked ordinary `vj run` to pass the real
VJBlog `/health` security-header test, plus focused async tests for a default
header, middleware override, custom status, locals, rejection, cancellation,
HEAD, and concurrent requests. The tests must cover VM and native execution
with identical HTTP status, headers, and body. Only after this equivalence is
established can the same route enter a VJ-versus-Node throughput benchmark.

The linked type-ID mismatch is a second real contract defect. `Response` is
declared in `responseModelCore.vj`, re-exported through `response.vj`, and
imported by `app.vj`. Linked execution registers additional descriptors under
importing modules. A global unqualified `vj_type_find_public("Response")` can
select a descriptor unrelated to the aggregate passed by a handler. The VM
terminal treats that one cached ID as the only valid response identity. This
must be repaired at type canonicalization, but broadening the terminal to
accept any six-field object would only conceal the async state loss.

There is a concrete ambiguity earlier in the type path. During a struct cast,
`ir_builder_cast_value_to_struct` replaces the semantic ID of every type named
`Request` or `Response` with an unqualified name hash. The runtime resolves
that legacy hash to the first registered descriptor with the name. Registration
order therefore affects the target of a cast when multiple linked modules
publish descriptors with the same name. The exact cast that created the
observed type-22 aggregate still needs instruction-level tracing; this code
path establishes an additional identity defect, not a proved sole cause of
that aggregate.

The compiler already records `origin_module_name` and `origin_name` on
reflection exports. Artifact metadata registers a descriptor by artifact-local
type ID under each publishing module. These two facts expose the missing link:
an imported or re-exported type reference must resolve through the export's
origin to its declaration descriptor before a cast or object construction
receives a runtime ID. Registering another same-name descriptor under the
consumer module does not establish that identity.

A focused source-lane reproduction now exists at
`tests/debug/reproResponseDeclarationIdentity.vj`. Two defining modules each
declare a same-shaped `Response`; a third module re-exports the first. The
current ordinary `vj run` reports runtime type ID 15 for all three values and
fails the assertion that the independent declaration has a distinct ID.
This directly proves a nominal identity collision beyond the HTTP framework.
It does not by itself establish the exact conversion that produced the
VJBlog type-22 aggregate; that still requires the response-boundary trace.

The construction path explains the collision: bytecode emission encodes
`IR_STRUCT_NEW` with a `struct_<field-count>_id_<hash>` descriptor, where the
hash uses only `IRType.name`. Native LLVM emission passes the same name hash
to `vj_rt_object_new_typed`. The runtime resolves that legacy hash to the
first registered descriptor with the name. `TypeStruct` and `IRType` now carry
the defining-module path and declaration offset, but the emitters still use
only the IR display name.
This is the point where distinct declarations lose their identity in both
execution tiers. A fix limited to reflection would leave object construction
incorrect.

The upstream semantic path originally discarded the defining module during
imported struct rebuilds and generic substitution. It now retains an
arena-owned module path and declaration offset, and IR lowering copies both.
It still does not carry that provenance into emitted constructor operands. Provenance must
remain immutable through substitutions, aliases, IR lowering, metadata
serialization, and artifact linking. A missing owner for a nominal source
declaration is a compiler error; guessing from the display name is not
acceptable.

The compiler-side key should contain a canonical defining module identity and
a declaration-local ID, while an instantiated generic additionally contains
canonical argument keys. The linker resolves those keys to validated artifact
descriptors and assigns process-local runtime IDs. Both bytecode and LLVM
object constructors consume the same linked ID mapping. Runtime reflection,
casts, typed catches, and HTTP protocol checks use that mapping as well.
The mapping is immutable after publication to execution workers; replacing an
artifact requires a new validated map before its code becomes executable.

The AST has a complete declaration node with a source offset, while
`ASTStructDecl` alone has no location. The semantic analyzer sees the enclosing
`ASTDecl` when it creates a local struct; imported rebuild helpers currently
receive only `ASTStructDecl*`. The enclosing declaration's byte offset is a
useful locator within one validated source snapshot, but it cannot be the
durable declaration identity: inserting unrelated text before it changes the
offset. The durable component must identify the declaration's owner path and
disambiguator within the defining module. A separate build fingerprint
validates the source and artifact snapshot, and a runtime generation separates
coexisting revisions. Generated declarations need an explicit compiler-assigned
origin ID in the same namespace. An importer
must carry the defining declaration reference from its export record; it must
not recreate identity from the imported display name or its own AST offset.
The current imported-struct rebuild call sites already hold an `ASTDecl*`
before passing only its `ASTStructDecl` member to the helper. Change that
helper boundary to accept the enclosing declaration directly. This retains
the source locator while the stable declaration path is constructed, without
searching the AST again or inferring a
container pointer from a union member. The local declaration path has the
same enclosing node. Generic substitution copies the key unchanged and adds
canonical argument keys only for the instantiated identity.

Artifact-local reflection type indices are not declaration IDs. The emitter
assigns them from each IR module's type vector, and the linker currently
copies the entry module's metadata blob into the linked container while
retaining dependency metadata separately in `call_type_graphs`.
The metadata emitter also has a name-only fallback in `metadata_type_id` when
the referenced IR type is not pointer-identical to a module type and its
semantic lookup misses. That fallback selects the first same-name type in
the local vector. It must be removed for nominal references as part of the
symbolic-key migration; otherwise field, parameter, and return type edges can
silently bind to a different declaration even after constructors are fixed.
`metadata_semantic_type_id` has a second fallback that compares names and
generic argument shapes, plus a name-only path for generic interface parents.
The first fallback cannot distinguish two same-shaped declarations from
different modules. Removing either fallback before interfaces carry source
provenance would turn valid references into unresolved edges. The migration
must cover structs and interfaces together, then remove both ambiguous
matching paths. Debug-local metadata also resolves by display name and must
be covered by the same reference scheme or explicitly remain non-authoritative
diagnostic data.

A bytecode-emission regression now places two same-name, same-shape struct
declarations in different defining modules and passes a separately rebuilt
semantic reference to the second one. Before the change, the call parameter's
artifact-local metadata ID selected the first declaration. The emitter now
compares defining module and declaration offset before accepting a nominal
match; the focused bytecode suite passes 63/63 and selects the second ID.
The isolated ReleaseFast product build succeeds. This repairs a metadata edge
but does not relocate object constructors: the cold-source identity fixture
still reports ID 15 for the source, re-export, and unrelated declaration.
The standard metadata schema now records the IR declaration's defining source
path, byte offset, and offset-presence flag. The writer, validator, deferred
scanner, parser, and owned runtime descriptor use the same version-14 record.
A focused roundtrip test verifies that the imported reference to the second
`Response` resolves to a descriptor retaining `/source/right.vj` and offset 11.
This is source provenance within an artifact, not yet a validated cross-artifact
identity or a constructor relocation. Runtime construction can still collide.
Rebuilding an imported `TypeStruct` can therefore receive a different local
index from the defining module. The linker must map every referenced
declaration key to the defining module's descriptor before execution, then
serialize a relocation table for constructors, casts, typed catches, and
reflection. A loader can assign process-local numeric IDs while validating
that table, but cannot treat any serialized process-local ID as permanent.

The relocation table belongs to the linked artifact, not to individual
request frames or the global legacy-name registry. Every relocation entry
must identify the defining module in the validated artifact graph, the
declaration-local identity, its applied type arguments, and the expected
descriptor kind. The content fingerprint authenticates the defining artifact;
an absolute source path alone is not a portable identity. Linking resolves
all entries against that graph and rejects missing or ambiguous targets.
Loading registers the descriptor closure referenced by executable startup
code, translates its relocation entries to process-local IDs, and publishes
that code only after all its references resolve. Unrelated deferred function
bodies and metadata graphs may remain lazy, but their relocations must be
resolved before those bodies become callable. Both bytecode constants and
native constructor operands address the same immutable table. This avoids
first-request resolution and gives imports, re-exports, reflection, and object
construction one identity source.

The current loader registers entry metadata in `vj_vm_load_module` and can
defer dependency metadata in `call_type_graphs`. A blanket eager registration
of every dependency would add startup work without fixing identity. The
linker currently copies the entry metadata blob and carries dependency graphs
separately; the new table therefore needs explicit references to both owners.
`vj_application_register_linked_artifact_metadata` can register those graphs
before prepared-state restoration, but ordinary VM module loading registers
only the module's main metadata blob. The reference resolver cannot assume a
single eager registry state across these entry paths. Admission must read the
validated descriptor graphs, resolve the executable startup closure, and
publish its mapping before `vj_vm_load_module` exposes callable entry code.
Deferred metadata registration can then remain lazy for descriptors unused by
that closure. A missing dependency graph or unresolved constructor reference
must reject the artifact at admission, rather than trigger a first-request
registry lookup.
The current `bc_serialize_startup_image_impl` passes
`compact_contract_graphs=false` and retains complete authenticated type
graphs; its independent `split_startup_bodies=true` argument affects code
layout only. The 24-byte contract compaction branch exists in the generic
serializer but is not selected by the current startup-image, deployment, or
ordinary serialization entry points. An earlier draft of this design
incorrectly described that branch as the startup-image behavior. Complete
graphs preserve version-14 declaration provenance today, but retention alone
does not validate or resolve a constructor's defining descriptor. The linked
image still needs a compact definition/reference closure for types addressed
by executable startup code or restored state; unrelated metadata can remain
deferred after the new closure is authoritative.
The application runner currently registers entry metadata and either defers
dependency graphs or selects graphs mentioned by prepared typed state. That
selection does not inspect startup bytecode constructor and type-test
references. Consequently, the graph bytes may be present in the image while
the defining descriptor is not registered when a startup constructor runs.
The admission transaction must compute the closure from executable references
as well as restored state, then bind both to the same descriptor map before
publishing startup functions. `vj_vm_load_module` currently registers only the
entry metadata directly; the application runner's separate graph policy is
not a substitute for this reference-driven admission check.
Publication is an admission transaction: validate the required artifact
identities and descriptor kinds, register only the startup closure, resolve
every startup relocation, then expose entry functions. Deferred bodies use
the same transaction before publication, outside a listener request. Any
failure rejects the artifact or body; it must not fall back to a global
same-name lookup.

The serialized representation needs three distinct tables:

| Table | Stored identity | Owner and lifetime |
| --- | --- | --- |
| Declaration definitions | Stable defining module identity, declaration path and kind, source locator, and descriptor-local index | Defining module artifact; authenticated with the module graph |
| Canonical type references | Definition index plus ordered canonical type-argument reference indices; structural types use an explicit structural tag | Linked artifact; immutable after validation |
| Relocations | Code or metadata site, expected operation and kind, canonical type-reference index | Linked artifact until load; resolved process-local ID map lives with the VM image |

The declaration definition table is the only place that creates nominal
identity. Imports and re-exports carry reference indices; neither registers
a new definition. The linker interns canonical references after checking
their defining artifacts, and rejects duplicate definitions for one key,
invalid indices, kind mismatches, generic arity mismatches, unsupported cycles,
and references outside the authenticated graph. A recursive field may refer
to its own already declared type index; recursive generic argument keys must
have an explicit bounded representation rather than recursively expanding
without limit. Serialized counts, offsets, and argument lengths require
overflow and bounds checks before allocation. The artifact format version
changes with these tables, and old name-hash constructors are rejected by the
new admission path instead of silently accepted as canonical references.
For each definition, the linker must check that the declaration path, kind,
and source locator belong to the defining module's validated build graph; consumer
modules may contain copies of the same type record but cannot claim ownership
of that definition. A path is a lookup key within the validated build graph,
not an identity or trust anchor by itself. The definition table stores the
resolved artifact identity and stable declaration path, while references
from importing modules point to that one definition. This avoids treating
the consumer's metadata digest as the defining type's identity.

## Executable type-reference contract

The compiler must enumerate references from the complete IR instruction graph,
including functions whose bodies will be materialized later. Enumeration does
not compile those bodies. Each module records a symbolic reference for every
nominal constructor, cast, typed test, catch, reflection edge, and native
allocation site. A reference carries the declaration key and ordered generic
argument references; field count and field names remain shape data rather
than identity. The compiler rejects a source nominal type with only one of
defining path or declaration offset present. Generated nominal declarations
need an explicit compiler-assigned key and cannot borrow a source name hash.

At link, a definition is owned by the metadata graph whose validated module
identity matches the reference's defining module. A consumer graph may repeat the
same descriptor shape but cannot become its owner. The linker resolves the
module identity through the authenticated dependency graph, checks declaration
path, kind, and source locator against that owner's descriptor, interns one definition key,
then interns instantiated reference keys. It emits relocation records keyed
by function index and code/IR site, with an expected operation and reference
index. A missing owner, duplicate owner, kind mismatch, incomplete provenance,
or unresolved generic argument rejects linking. The artifact manifest's
source fingerprint, not the absolute path, authenticates the owner.

The linked bytecode format must advance its exact version when it gains these
tables. Place the fixed-size table directory after the complete call-type
graph section and before async resume points, so mapped startup images can
validate counts and ranges without scanning textual manifests. Table payloads
stay in the authenticated bytecode image; the deserializer bounds-checks
every offset, count, and reference before allocating. Old format artifacts
fail version admission and rebuild from source. A new nominal opcode operand
cannot silently fall back to the old textual `struct_*_id_<hash>` constant.

On load, the VM selects the descriptor graphs required by startup-function
relocations and restored typed state, registers those definitions, resolves
the reference table to a dense process-local descriptor-ID array, and only
then publishes startup code and `listener.ready`. The array belongs to the
loaded image, is immutable for all workers, and is released after the last
code user. Deferred bodies already have their symbolic references in the
artifact; their body publication validates and resolves any remaining entries
before that body becomes callable. Native code addresses the same array by
reference index instead of embedding a source-name hash or a process ID.

Acceptance requires the same source, re-export, and unrelated same-name
declarations to have equal/equal/different runtime IDs through cold source,
validated warm artifact, startup image, VM baseline, and native execution.
Malformed or stale definition/reference/relocation records must reject the
artifact before user code runs. A real VJBlog `/health` request must preserve
default headers across the async response boundary. Only after these
correctness gates pass may startup and throughput numbers be compared with
the equivalent Node workload.

The first executable invariant is now enforced: a serialized declaration
origin must contain both a nonempty defining path and an offset-presence flag,
or contain neither. The emitter rejects an incomplete IR origin; the artifact
validator and runtime parser reject an incomplete serialized origin. A focused
negative test mutates an otherwise valid metadata artifact, recomputes its
digest, and still observes validation failure. Bytecode tests pass 63/63 and
the ReleaseFast product build succeeds. The cold-source identity fixture still
reports `source=15 reexport=15 other=15`; the linked reference table and
constructor relocation are not implemented yet.

At load, the VM builds one dense `reference index -> runtime descriptor ID`
array for the admitted code closure. Bytecode operands use reference indices;
native code reads the same resolved array through an image-owned symbol or
constant slot. The array is immutable while those functions execute, including
across worker threads. A new image or artifact revision gets a new array and
new code publication; neither an old worker nor a deferred body may observe
an in-place ID remap. Metadata edges for fields, parameters, returns, casts,
typed catches, and reflection are resolved through the same array. This makes
the constructor and metadata paths agree on identity by construction.

The semantic representation owns the declaration key in the type arena. IR
copies an immutable value of that key; bytecode and native compilation encode
symbolic relocation slots. The linked artifact owns the resolved key table;
the VM owns the process-local ID map for its lifetime. Mapping publication is
all-or-nothing before user code or listener startup. An unresolved key,
duplicate defining descriptor, wrong generic arity, or stale source/artifact
fingerprint rejects the image. No runtime first-match scan or first-request
compilation may repair it after admission.

The IR struct type now owns a heap copy of the defining module path, the
declaration offset, and a graph of applied generic argument types. IR
destruction releases the path and argument array with the reachable type
graph. Focused IR Builder tests release the semantic type arena before
checking the IR origin and cover a generic instance; all 37 tests pass. The
isolated ReleaseFast product build also succeeds with this change. Canonical generic argument keys,
symbolic artifact relocations, and runtime ID resolution are still pending; bytecode
and LLVM object constructors continue to hash the display name.

The semantic interface representation now also has an arena-owned defining
module path and declaration offset. Local interface collection assigns both;
generic substitution and instantiation preserve them, and conflicting
assignments are rejected. A focused type-system regression covers an actual
instantiated generic interface and two same-name source owners. Direct imports
borrow the defining module's semantic type; an integration test verifies that
the imported interface retains the canonical defining path and declaration
offset. IR lowering retains both fields and the applied generic arguments on
the interface's pointer representation, independently of the semantic arena.
The type suite passes 61/61, interface semantic analysis passes 7/7, semantic
analysis passes 45/45, and IR Builder tests pass 38/38. Re-export chains,
artifact references, and removal of the metadata name fallbacks remain
incomplete. No runtime identity correction or performance improvement is
claimed from this step.

The first semantic ownership step is implemented: `TypeStruct` now carries an
arena-owned defining module path. Local declaration creation and imported
rebuilds assign it, generic substitution and instantiation preserve it, and a
conflicting reassignment fails. The focused type-system suite passes 60/60
including an ownership and generic-instantiation regression; the semantic
analyzer and type-checker suites pass 44/44 and 45/45 respectively. This does not
change emitted runtime IDs yet; the explicit cold-source reproduction still
fails with all three values reporting ID 15. The remaining IR, artifact, VM, native,
and HTTP work below is required before the identity contract is repaired.

The semantic struct now also retains the enclosing declaration's source byte
offset, including an offset of zero. Imported rebuild helpers receive the
enclosing `ASTDecl` instead of only its struct member; local declaration
creation and generic substitution/instantiation preserve the same offset.
An isolated ReleaseFast build and the focused type, semantic-analyzer, and
type-checker test targets succeeded after this change. This is compiler
provenance only: emitted bytecode and LLVM still use the unqualified IR name,
so no runtime identity or HTTP correction is claimed.

The next source inspection narrows the loss of identity further. The IR builder
receives the semantic `Type*`, but `ir_builder_append_type_identity` formats a
struct as its display name and applied arguments. It does not include the
defining module, so two declarations with the same name still receive the
same IR name. The bytecode emitter then hashes that IR name into a legacy
type ID in both ordinary object construction and typed database-row
construction. LLVM object construction hashes the same name. The runtime's
`type_resolve_legacy_id_impl` scans registered descriptors and returns the
first matching name hash. These are four consumers of one insufficient key;
changing only the bytecode object opcode would leave native and database
objects inconsistent.

The VM boundary confirms the missing link. `IR_STRUCT_NEW` writes a textual
`BC_TYPE_OBJECT` constant and `BC_O_NEW` carries its 16-bit constant index.
The linker remaps that index while merging constant pools, but does not
resolve the referenced declaration. On the first execution of each constant,
`vj_vm_new_typed_object_impl` parses the descriptor, calls
`vj_type_resolve_legacy_id`, and caches the resulting process ID. Both the
switch interpreter and direct-threaded interpreter use this path. Baseline and
mid-tier execution also consume the same opcode. The native backend embeds a
name hash for `vj_rt_object_new_typed`. Thus compilation, linking, and load
all leave nominal identity unresolved until execution or native allocation.
This is an admission-boundary defect, not an isolated hash-table cost.

The September 26 cold-source product reproduction still prints
`source=15 reexport=15 other=15` and fails the independent-declaration
assertion after the metadata schema change. This confirms that preserving
provenance in reflection metadata alone does not alter executable type
identity. `ir_builder_runtime_type_id_for_semantic` also hashes a formatted
display name for struct type tests, while the `Request`/`Response` cast path
overrides its result with another unqualified name hash. The same symbolic
reference must therefore drive construction, casts, typed catches, and
reflection. Changing any one consumer independently would leave inconsistent
identity semantics.

### Executable type-reference decision

The current IR already carries `defining_module_path`, `declaration_offset`,
and generic argument references; metadata version 14 serializes the first
two fields. The executable constructor drops them: bytecode writes
`struct_<field-count>_id_<name-hash>` into a type constant, and LLVM passes
the same name hash to `vj_rt_object_new_typed`. The VM resolves that hash on
first execution. This precisely identifies the boundary to replace. The
source reproduction remains red on the current ReleaseFast product binary;
there is no evidence that metadata serialization alone repaired execution.

The linked artifact already retains every input module's STANDARD metadata
graph in `call_type_graphs`, separate from its entry-only inspection metadata.
Each graph has a content identity and artifact-local type IDs. Reuse this
execution-owned graph set as the nominal definition source. A typed
constructor reference contains a graph identity plus a type ID within that
graph; its target descriptor contains the defining source identity,
declaration kind and offset, and generic argument references. The source path
is scoped by the validated source-graph fingerprint; a bare path or offset is
insufficient after edits. Each source-owned emitted function already carries
`constraint_owner_identity`, the identity of its defining execution type
graph, and bytecode serialization preserves that field. A nominal constructor
addresses a typed constant containing the graph identity and artifact-local
type ID. The graph identity is stored once per deduplicated constant rather
than once per instruction. This also covers generated functions and imported
constructors whose defining graph differs from the containing function's
invocation-constraint graph. The linker validates all
referenced graph/type pairs and deduplicates equal declaration origins across
imports and re-exports. It publishes an immutable
artifact-reference-to-runtime-ID map before any body that uses those
references becomes callable. Deferred bodies receive the same validation at
materialization, before execution. The native backend uses a relocation or
constant slot filled from this same resolved map; it must not independently
hash the type name.

The reference encoding must be typed artifact data, not another printable
`BC_TYPE_STRING` constant. `bc_const_add_type` currently stores type
descriptors as strings and deduplicates equal text within a module; the
linker also interns equal string constants across modules. Encoding an origin
inside a display string would keep semantic identity coupled to printable
format and expose it to string interning. `BC_O_NEW` currently has a 16-bit
constant operand, so the format change must either define a checked 16-bit
reference limit or widen the opcode; silent truncation and index-zero
fallback are invalid. The serializer, linker remapper, startup-image reader,
ordinary VM loader, and native object constructor must agree on the same
versioned tagged constant and bounds check. Bytecode 1.6 now defines
`BC_TYPE_NOMINAL_OBJECT` with graph identity, local type ID, and a separate
field-schema string index. The schema is for allocation layout and diagnostics;
it never authorizes nominal identity. Serialization rejects a missing graph,
invalid local ID, or invalid schema index. The linker remaps the schema index
without merging distinct graph/type references. The focused serialization and
linked round-trip cases pass, and the verifier rejects loading a type reference
as a runtime value. No executable constructor emits this tag yet.

The runtime registry now exposes an exact graph-identity/local-type-ID lookup.
It returns no descriptor for a zero, missing, or ambiguous pair and keeps
same-name declarations from different graphs distinct. The focused
`test-legacy-type-ids` target passed all three cases after this addition.
This is only the registry resolution primitive. Constructors still emit and
execute legacy name hashes; the source identity reproduction remains red, and
the HTTP response contract is not repaired by this change. A graph lookup
must be resolved and cached at an artifact admission boundary rather than
linearly rescanned on each object allocation.

As an initial fail-closed guard, the current bytecode emitter now rejects
array and object constructor type-constant indices that exceed the existing
16-bit operand range or could not be allocated. Previously it truncated an
oversized index or substituted constant zero, which could turn an invalid
type reference into a different executable object. The focused bytecode suite
passes 63/63 after the guard. This guard does not supply declaration identity:
the name-only constructor descriptor and runtime lookup still require the
reference-table migration above.

The original verifier could not safely declare every `BC_O_NEW 0` invalid:
`IR_STRUCT_NEW` used the same opcode for nominal and dynamic objects. The
version 1.5 opcode split below removed that ambiguity. The remaining
admission problem is different: a syntactically valid `struct_` descriptor
can still name the wrong declaration because its numeric ID is a hash of the
unqualified name. Checking the string prefix or operand bounds cannot prove
nominal identity.

The first format split is now implemented as bytecode version 1.5:
`BC_O_NEW_DYNAMIC` explicitly allocates an untyped object, while `BC_O_NEW`
requires a struct descriptor. The switch and direct-threaded interpreters,
baseline builtin, and mid-tier nominal allocation path no longer convert an
unresolved nominal descriptor into an untyped object. The mid-tier currently
declines to compile the new dynamic opcode, so it remains on the baseline or
interpreter tier until native dynamic allocation is added. The standalone
bytecode verifier rejects a nominal constructor whose constant does not
refer to a struct descriptor; its focused negative test passes. This split
removes the ambiguity needed for future admission-time validation, but the
ordinary VM module loader does not yet invoke that verification for every
body, and the nominal reference still uses the old name-based descriptor.

The existing `metadata_distinguishes_same_name_declarations` test proves that
metadata edges can select the second declaration, but it emits no
`IR_STRUCT_NEW` and therefore cannot test executable identity. The
implementation regression must create constructors for the two IR types,
inspect their encoded nominal references after bytecode emission and linking,
round-trip the artifact, and execute both constructors. It must assert that a
re-export resolves to the first declaration and an independent same-name
declaration resolves to a different descriptor. A native execution of the
same source fixture is required because LLVM currently embeds the same
name-only hash. Merely extending the metadata test would leave the observed
`source=15 reexport=15 other=15` failure untouched.

This is a format and admission change. Old constructor constants are rejected
under the new artifact version rather than silently interpreted under the
new rule. A dynamic anonymous object uses an explicit dynamic-object
representation, so missing nominal metadata cannot fall through to an
untyped object. The first implementation gate is the existing
`reproResponseDeclarationIdentity.vj`: source and re-export values must have
one ID, and the independent same-name declaration must have another. The
same assertions then run from an ordinary linked image and native execution
before the HTTP response terminal adopts the new IDs.

The JVM specification keeps class and interface references symbolic in the
runtime constant pool and resolves them under the defining loader's rules.
Go's linker builds reflection typelinks from actual type symbols and emits
relocations to those symbols. LLVM distinguishes a referenced global symbol
from an `unnamed_addr` constant whose address is not significant. These
mechanisms differ in when they resolve references, but each preserves an
explicit definition relationship; none relies on choosing the first runtime
descriptor with a matching display name. VJ should resolve startup-closure
references during artifact admission and resolve deferred-body references
before their publication. This retains VJ's lazy bodies without making an HTTP
request pay for identity resolution. The costs are an artifact reference table,
link-time validation, and an immutable process-local mapping per loaded image.

Primary sources:

- [JVM specification, loading and resolution](https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-5.html)
- [Go linker typelink implementation](https://go.dev/src/cmd/link/internal/ld/typelink.go)
- [LLVM language reference, global values and unnamed addresses](https://llvm.org/docs/LangRef.html)

The current interpreter treats a null result with no VM error as permission
to allocate an untyped zero-field object. The emitter can also write index
zero when the type constant cannot be created. A malformed or missing nominal
reference can therefore become a valid-looking but incorrect object. New
artifact validation must reject these references before executable code is
published. A missing relocation is not a dynamic-object request; dynamic
objects need their own explicit opcode or type tag. The old textual parser
and global legacy-name resolver must leave the new nominal object path once
the relocation table is complete.

The existing `bc_verify` checks the bounds of `BC_CONST` and several other
operands, but has no `BC_O_NEW` type-reference check. The ordinary VM module
load path does not call `bc_verify`. Strengthening that standalone verifier
alone would leave the product path exposed. The authoritative admission check
must run as part of authenticated deserialization/module load and must cover
relocated startup bodies and later materialized bodies before they become
callable. The verifier may share the same decoder, but cannot be the only
caller of the validation logic.

Semantic `Type` and IR `IRType` already carry a defining module path and
declaration offset. Per-module metadata serialization writes those fields and
artifact-local type IDs. Object-construction operands discard the origin and
emit a name hash. `linker_link` copies only the entry module's inspection
metadata into a linked artifact, but it also appends every input module's
STANDARD `call_type_graph`. The latter is execution-owned and survives the
linked artifact round trip; the former is insufficient for imported
declarations. The `MINIMAL` inspection profile omits its type graph, so
nominal execution must depend on the retained execution graphs instead of
optional reflection metadata.

The compiler must emit typed references into those existing execution graphs.
The linker validates each graph identity and artifact-local type ID, rejects
missing or ambiguous origins, and relocates constructor/cast/type-test
operands as needed. The authenticated loader resolves only the needed startup
closure to process-local runtime IDs before execution; deferred bodies undergo
the same admission before publication. A process-local ID is never
serialized. The old name-hash resolver is forbidden for new nominal artifacts
and may remain only inside an explicitly versioned legacy migration boundary.

The first compiler invariant is that every nominal `IR_STRUCT_NEW` type maps to
exactly one entry in an execution-owned STANDARD graph. The current
`metadata_type_id` helper can return zero when an origin-bearing semantic type
is absent from the module's IR type list. Zero must be a compile error for a
nominal constructor. Before emission, the compiler must add or resolve the
defining declaration and all referenced generic arguments in the graph, then
prove that the selected entry has the same defining module path, declaration
offset, kind, and generic argument identity as the IR constructor type. A
same-name fallback is forbidden. A function's `constraint_owner_identity`
identifies its invocation-constraint graph, while the constructor's typed
constant identifies the declaration graph explicitly. The two graphs may
differ for imported declarations.
The STANDARD graph is now constructed before function bodies are emitted, so
the emitter has that graph identity available when typed constructor references
are introduced. The 65-case bytecode suite passes. This does not change
constructor encoding or repair the source identity failure.

The runtime invariant is that allocation never searches the global registry by
display name or rescans the graph registry per object. Artifact admission
builds a bounded table from validated graph/type pairs to process-local type
IDs. A constructor in an eagerly published body uses a resolved table slot;
the same resolution occurs before publishing a lazy body. A missing graph,
zero or out-of-range local ID, duplicate pair, or mismatched declaration origin
rejects publication. The table owns no source compiler objects and remains
valid for the lifetime of the loaded module. Linker relocation must preserve
the original emitting graph for each function, including functions imported
through barrels. Native compilation reads the admitted slot rather than
recomputing the name hash. This keeps first request work to allocation and
ordinary field initialization rather than metadata discovery.

### Cross-graph canonicalization gate

The tagged constant establishes an exact address inside one metadata graph;
it does not establish global declaration identity by itself. The same imported
declaration can be copied into two module graphs, giving it two graph/type
pairs. The current metadata registrar assigns registry IDs per graph and does
not canonicalize those copies. Emitting the new constant into constructors
before resolving this would preserve the re-export bug under a different
encoding. The linker must identify the graph that owns each source declaration
or canonicalize every validated copy to one runtime descriptor. A matching
display name is insufficient; a match must include the defining source origin,
declaration offset, kind, and applied generic arguments within the validated
source graph. A missing or conflicting owner fails admission. This ownership
mapping must be immutable for the loaded artifact and reused by VM, baseline,
mid-tier, and native code.

The ordinary split artifacts for `reproResponseDeclarationIdentity.vj` confirm
the copy, rather than merely suggesting it from the IR implementation. The
source module's STANDARD graph names its own source path and stores `Response`
at local type ID 3 with declaration offset 7. The entry module's STANDARD
graph stores that same source path and offset as local type ID 4, while the
independent `responseIdentityOther.vj` declaration appears at local ID 2 with
the same offset but a different source path. The expanded source reproduction
constructs `SourceResponse` directly in the importer; it currently prints
`source=15 importedDirect=15 reexport=15 other=15` and fails only the
independent-declaration assertion because the old name hash merges all four.
These observed graph IDs are local to this fixture and are not stable ABI
numbers. They prove that a graph/type pair alone would split one declaration
across importing modules unless ownership is canonicalized.

For source-owned nominal declarations, the linker should relocate each typed
reference to the graph whose module path equals the referenced type's defining
module path, then select the type entry with matching declaration offset,
kind, and generic arguments. It must verify that the source path is present in
the authenticated dependency graph and that exactly one owner matches. The
local imported copy is useful for semantic checking but is not the executable
identity. The resolved owner graph/type pair is serialized, and the VM
registers only referenced owner graphs before publishing their bodies. A
generic instantiation absent from the owner graph requires an explicit
canonical instantiation record keyed by its owner declaration and argument
identities; silently choosing the uninstantiated declaration is invalid.
The existing bytecode metadata validator now exposes a read-only type-origin
visitor to the linker. It returns the graph's module path, each type's source
origin, declaration offset, kind, derived edges, and encoded applied arguments
without adding a second metadata parser. The linker now relocates tagged
nominal constants to the unique defining graph when the owner contains the
same declaration and normalized argument identities. The focused linked test
proves that an importer copy and its owner converge while an unrelated
same-name declaration stays distinct; linking without the owner fails. The
bytecode suite passes 66/66. This is a build-time transformation: runtime
allocation does not perform the graph search. A generic specialization absent
from the owner graph still needs an explicit canonical instantiation record;
the current linker rejects such an unresolved reference. The emitter and VM
do not yet use the tagged constants for executable constructors, so the
source identity reproduction remains red.

Go provides a useful constraint rather than a literal implementation to copy:
its [linker emits type links](https://go.dev/src/cmd/link/internal/ld/typelink.go),
and its [runtime describes canonical type descriptor pointers and cross-module
type mapping](https://go.dev/src/runtime/type.go). VJ has separately serialized
module graphs, so it needs an explicit cross-graph canonicalization step before
the process-local type IDs become safe to publish. The tradeoff is link or
admission work proportional to referenced nominal types; the benefit is that
allocation and type tests use resolved IDs without repeated graph searches.

The ordinary startup image also exposed a separate correctness defect: the
server launcher set a fixed VJBlog capability mask for every artifact. It
overrode an image manifest that requested reflection, so an unchanged
`vj run` failed with an undefined `_reflect_type_id` before the identity
assertion. Removing that launcher override lets the application runner select
the validated artifact capability mask. The same ordinary image now reaches
the intended assertion and reports all three values as type ID 15. This is a
startup correctness repair, not evidence of a startup or throughput gain.

## Mechanisms from mature runtimes

Node's [`http.OutgoingMessage`](https://nodejs.org/api/http.html#class-httpoutgoingmessage)
holds pending headers on the response object until headers are sent. Its
header update and commit operations act on that same response owner. VJ can
borrow the single-owner rule, but its VM response frame has a stack-scoped
execution context, so an async continuation needs an explicit owned transfer.

The [Go type specification](https://go.dev/ref/spec) distinguishes an alias,
which denotes the same type, from a new defined type. The
[Rust compiler's definition IDs](https://rustc-dev-guide.rust-lang.org/hir.html)
identify declarations independently of a local reference name. The
[JVM class identity rule](https://docs.oracle.com/javase/specs/jvms/se19/html/jvms-5.html)
uses the binary name together with its defining loader. For VJ, these point
to one declaration identity carried through imports and linking, with module
and artifact ownership explicit. An unqualified name hash is insufficient.
The [LLVM language reference](https://llvm.org/docs/LangRef.html) describes
linking modules by resolving forward declarations and merging symbol tables.
VJ needs the corresponding unresolved-reference discipline for nominal types,
but its bytecode image must also validate source and artifact identities before
publishing a resolved reference. Resolving every dependency descriptor at
startup would increase cold and warm startup work; resolving only the
executable startup closure keeps unrelated deferred bodies lazy. The tradeoff
is an explicit admission step for each later body, outside the listener's
request path.

### Executable body admission boundary

The current product path has two distinct lazy-body producers. A mapped
linked artifact copies an authenticated function slice into its code buffer
in `bc_materialize_mapped_function_body_impl` and immediately changes the
function state to `BC_FUNC_BODY_READY`. A source-retained module can compile
a lazy IR function later; `bc_materialize_function_body_impl` may append both
constants and nested functions. `vj_vm_ensure_lazy_function_body_impl` only
checks the provider's Boolean result and the ready state. Neither path
currently validates and binds the nominal references introduced by a newly
available body. `vj_vm_new_typed_object_impl` grows the constant cache and
parses a descriptor on first construction, which is too late to reject a bad
artifact before its body becomes executable.

The owning transaction must be body admission, between production of a
complete body and publication of `BC_FUNC_BODY_READY`. It must enumerate that
body's nominal operands, verify the opcode and constant kinds, validate every
graph/type/schema reference against the retained execution graphs, resolve
each reference to its canonical defining descriptor, and populate immutable
per-module constant-cache slots with the process-local type IDs and allocation
schemas. The transaction fails closed without publishing the body if any
reference is missing, ambiguous, malformed, or cannot be allocated. The
interpreter, baseline tier, mid tier, and native entry must read the same
admitted slot; no execution tier may repeat name-based resolution. The owner
VM serializes publication with execution or otherwise uses an explicit
release/acquire handoff before another worker can call the body.

This requires changing the existing function state machine, not adding a
check after `vj_vm_ensure_lazy_function_body_impl` returns. Both body producers
currently set `BC_FUNC_BODY_READY` themselves. They must instead leave a
complete but unpublished body in an admission-pending state. The VM admits the
body and changes it to ready only after its reference bindings and cache slots
are complete. Failure changes it to failed and releases any unpublished cache
allocation. A ready body is immutable with respect to its constructor
references. The provider callback cannot report success merely because bytes
were copied or emitted; it reports a complete candidate for VM admission.
This avoids a race in which another tier observes ready while the first
caller is still validating type references.

For a linked image, the build pipeline already sees every complete function
body. It should serialize a checked function-to-reference index alongside the
lazy slices, so startup admission can bind only references in the executable
startup closure without paging through unrelated bodies. The index is
advisory only for which references to visit: its bounds, function identity,
constant kinds, and slice checksum must be authenticated together, and body
admission rechecks the actual decoded operands before publication. An absent
or inconsistent index rejects that artifact version and recompiles from
source; it does not silently scan or accept an unchecked body. Source-lazy
emission builds the same index when a body is complete, then binds its newly
appended references before marking the function ready. The constant cache
grows as part of this transaction, not from a constructor on the request
path.

`vj_vm_load_module` currently registers only the entry module metadata and
may deliberately defer it. The execution graph collection in
`call_type_graphs` has a separate purpose: it owns the canonical descriptors
required by tagged constructor references. Body admission registers the
referenced graphs under their authenticated identities, then resolves their
graph-local IDs through the canonical declaration table. A split source
module may carry an imported reference before its owner graph is available;
the canonical entry must remain stable until that graph completes it.
Ordinary reflection metadata may remain deferred. The
graph registration and cache binding must be idempotent across multiple
functions referencing one type, while a failed body cannot leave a callable
function with partially bound slots. Module replacement creates a new
binding generation; it never rewrites the IDs of an executing generation.

An attempted constructor migration exposed another required boundary on
September 26. A complete linked image canonicalized imported constructors
and the same-name reproduction passed. The ordinary source-entry plus
dependency-image path failed: the entry's imported `Response` was registered
from the entry graph before the defining source module's graph existed in the
VM. Looking up only an already registered owner therefore rejected a legal
source program. Before that owner check, the same source lane assigned the
imported constructor a different runtime ID from constructors inside the
defining module. The linked result cannot certify the ordinary source lane.
The incomplete emitter, loader, and bytecode-version changes from that
attempt were withdrawn; the reproduction remains a failing correctness gate.

Canonicalization must be independent of metadata registration order. The
compiler must carry a stable defining-module and declaration path, with
ordered canonical generic argument identities. The byte offset remains a
source locator and a validation input, not the durable key. A separate
validated source or API fingerprint binds a reference to the compiled
snapshot. A runtime generation distinguishes coexisting revisions during hot
reload. The runtime needs one
canonical nominal-identity table, with artifact graph/local references as
aliases to that identity. The first imported reference may establish an
unresolved canonical entry, and later owner metadata must complete that same
entry without changing its runtime identity. Missing owner completion must
fail before a body requiring the full layout is published. Linked-image
relocation and split-source admission must use the same key and reject the
same conflicts. Constructor allocation, casts, reflection, typed catches,
native code, and HTTP terminal checks must consume the canonical ID; changing
only object construction would leave those layers inconsistent.

These are three separate identities with different lifetimes:

| Identity | Contents | Purpose |
| --- | --- | --- |
| Semantic declaration | Defining module, owner/declaration path, kind, and canonical type arguments | Preserve alias and re-export identity across compilation sessions and source movement |
| Validated artifact snapshot | Compiler/ABI identity and authenticated source or API fingerprints | Reject stale or incompatible code and metadata without changing semantic identity after an unrelated body edit |
| Runtime generation | VM-owned loaded-module generation plus semantic declaration | Keep simultaneously loaded revisions distinct; map all importing graph/local references in that generation to one process-local type ID |

Rust's compiler distinguishes a session-local `DefId` from a stable `DefPath`
and rebinds the stable form when loading incremental results. Its
`DefPathHash` includes a stable crate identity and checks crate ID collisions.
VJ should borrow that separation, while retaining exact authenticated
artifact checks rather than trusting a hash alone. The JVM identifies a class
by binary name and defining loader, so importer load order does not create a
new class identity. Go distinguishes an alias from a new defined type; VJ's
re-export must preserve the former relationship. These mechanisms support a
definition-owned key, not a consumer-local metadata ID or unqualified name.
See the [Rust incremental compiler guide](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html),
[Rust `DefPathHash` source](https://github.com/rust-lang/rust/blob/main/compiler/rustc_span/src/def_id.rs),
[JVM loading specification](https://docs.oracle.com/javase/specs/jvms/se25/html/jvms-5.html),
and [Go type declarations](https://go.dev/ref/spec#Type_declarations).

The current `TypeStruct` and `IRType` carry a defining path and byte offset,
but no stable declaration path or generation. Standard metadata version 14
serializes the same pair. The semantic pack verifies a source file hash when
loading, but its `VJModule` record does not expose that verified fingerprint
as a nominal type key. Therefore the existing metadata cannot implement this
contract merely by adding a runtime lookup. The next implementation boundary
is to define and propagate the stable declaration reference from the owner
export through semantic imports, IR, metadata, and split/linked artifacts,
then build the generation-local canonical table before any constructor body
is published. VJ's grammar admits `struct_decl` as a statement, so a module
path and short type name are insufficient for a nested declaration. The
declaration path must include the lexical owner chain and a declaration-local
discriminator; an absolute byte offset alone is insufficient. The path must
remain unchanged for edits outside that owner chain. Moving or restructuring
the declaring scope is an explicit identity change unless the compiler can
prove that its lexical path remains the same.
The current product path does not yet execute this grammar case:
`tests/debug/reproNestedStructDeclaration.vj` fails because the direct block
parser stores a raw `ASTDecl` in its `ASTStmt` array, which the macro traversal
rejects as an expression outside the parser arena. Wrapping that declaration
as `STMT_DECL` exposes a second failure: lazy function compilation cannot
resolve the local type. The parser-only change was withdrawn. Nested type
identity must either be implemented end to end or the syntax must be removed
from the language contract; neither outcome can be inferred from the grammar
entry alone.
The compiler must reject duplicate paths within one defining module rather
than silently merging them. A package rename, declaration move, hot reload
with two source revisions, nested same-name declarations, and generic
instantiations need explicit expected-identity tests.

Acceptance must exercise both producers. A linked lazy body and a source-lazy
body must each construct an imported type and an unrelated same-name type;
the import and re-export must share one runtime identity, and the independent
declaration must differ. Corrupting a graph ID, local type ID, schema index,
or function reference index must fail before the affected body executes.
The test must observe zero first-constructor metadata registration or cache
growth, and compare VM and native results. Only then can response promotion
and the equivalent HTTP benchmark use these objects as valid inputs.

## Architecture decision to complete before implementation

The current nominal identity failure is now pinned to a specific data-flow
break, rather than only to the HTTP symptom. `bytecode_emitter.cpp` encodes a
nominal constructor as `struct_<field-count>_id_<hash>` where the hash is
computed from the unqualified type name. `vm.cpp` parses that integer and
passes it through `vj_type_resolve_legacy_id`. A source module defining
`Response` and an unrelated module defining another `Response` therefore
produce the same constructor key. On September 26, an ordinary
`vj run tests/debug/reproResponseDeclarationIdentity.vj` printed
`source=15 importedDirect=15 reexport=15 other=15` and failed its
distinct-declaration assertion. Its startup trace selected
`artifact.accepted.linked-image`; this run proves that the linked-image lane
has the defect and must not be labeled a cold source-lane result. The separate
dynamic-object opcode removed the constructor's
dynamic fallback, but it did not change this nominal identity encoding.

The source lane was checked independently with a temporary, uniquely named
copy of the same entry beside its relative imports. The ordinary launcher
reported parse, semantic analysis, IR, bytecode generation, and
`artifact=source-entry+dependency-image`. It printed the same four ID values
and failed the same assertion. The temporary entry was removed afterward.
Changing `VJ_RUN_CACHE_DIR` alone was insufficient to force this lane: the
launcher still accepted a linked image, so an execution trace is required
when attributing a reproduction to a startup path.

The source-entry trace also fixes the loader boundary. The VM loads the
dependency image with 55 type graphs, then the entry module with one graph;
the two defining test modules each load with one graph afterward. The entry
and each defining module therefore have separate graph-local type IDs in
this lane. A constructor emitted in the entry graph cannot use its local ID
as a process-wide runtime ID, and canonicalization cannot assume that the
defining graph has already been registered. The loader must resolve graph
references against a declaration table before publishing executable bodies,
including lazy bodies materialized later. This evidence rules out a
constructor-only fix that calls the current name-based registry lookup.

This is an artifact schema and admission problem. A runtime lookup cannot
recover the defining declaration after the emitter has discarded it. The
compiler must carry a stable defining-module/declaration reference from
semantic type through IR and bytecode, including type kind and recursively
encoded generic arguments. Each metadata graph supplies a validated
graph-local alias to that declaration. The linker deduplicates aliases to one
declaration and keeps unrelated same-name declarations separate. The loader
binds each alias to a generation-local canonical type ID before publishing a
body that constructs, casts, tests, catches, or passes that type to native
code. The owner graph may arrive after an imported reference on the ordinary
source lane; admission must create an unresolved canonical entry and complete
it from the owner graph before publishing a body that needs its layout. A
missing or ambiguous owner rejects admission. Native code must consume the
same resolved table instead of recomputing a name hash.

The current metadata registry cannot implement that contract through its
existing lookup alone. Registration allocates an ID for each
`(module name, artifact-local type ID)` pair. Its
`type_find_by_artifact_identity` lookup scans registered descriptors; it has
no mapping from an importing graph's type reference to the defining graph's
descriptor. The generation-local table therefore needs two indexes: a
declaration key to one canonical runtime ID, and every validated
`(graph identity, local type ID)` alias to that canonical ID. Registering an
import alias before its owner must reserve the same canonical entry without
publishing an incomplete layout. Owner registration completes the entry and
validates its layout and type arguments. An incompatible duplicate rejects
the graph rather than replacing metadata according to registration order.
Reflection, object construction, casts, and native boundary checks must read
the same table; otherwise a constructor fix leaves observable type IDs split.

The current registry can hold separate descriptors, but its defining module
path and byte offset are source locators, not a durable declaration key. The
linked-image relocation already retains execution-owned type graphs; the
ordinary source lane can encounter an imported reference before its owner
graph is registered. Both lanes therefore need the same canonical table and
owner-completion rule, independent of registration order. Imports,
re-exports, and generic instantiations must preserve one origin key. The DB
typed-row emitter independently builds the same name-hash object descriptor
and must migrate with ordinary struct construction.

The current registry now preflights nominal declaration layouts before it
publishes graph-local type aliases. The conflict regression checks that an
artifact rejected for an incompatible declaration leaves its earlier type
reference unbound; the focused bytecode suite passes 67/67. This closes one
partial-registration failure, but it is not transactional admission for every
possible parse, allocation, or metadata-update failure. The canonical key
still uses a source byte offset, and a constructor can still materialize a
deferred graph during execution. Neither behavior satisfies the final
declaration-key and pre-execution admission contract above.

Migration should advance the bytecode and startup-image format together,
reject old nominal constructor records on the ordinary selector, and rebuild
them from source. The new record can retain a display name for diagnostics,
but the display name never authorizes identity. The first acceptance gate is
the source reproduction, followed by a validated linked image and native
execution of the same declarations. Only then should response promotion and
HTTP terminal changes consume the new identity contract. The independent
`X-Content-Type-Options` failure remains an end-to-end HTTP gate.

An async continuation needs one explicit promotion operation from the
owner-local response capability to a stable response value. It must transfer
status, application defaults, custom header mutations, locals, request
identity, and the exactly-once commit owner. It must either retain the sink
with an owned lifetime or promote the state into owned storage with the same
logical commit owner;
it cannot copy fields that the direct capability deliberately leaves null.
The promoted request and response must share one connection identity and
owner-loop thread. Cancellation and shutdown must release that lifetime once.
If promotion fails, request dispatch must report failure and close or commit
an error explicitly. No partial response may fall through to a reduced
terminal contract.

The owner-local sink and public aggregate remain separate representations
until promotion. Header precedence is application defaults followed by
per-request overrides; API transport policy canonicalizes request ID and
cache control at the terminal. Header names and values reject CR/LF injection.
Neither representation may expose borrowed request/header bytes after the
owner scope ends. A successful promotion cannot allocate an extra public
request/response pair on synchronous routes.

Separately, one source declaration must have one canonical runtime identity
across imports, re-exports, the linked image, and VM/native execution. An
alias may have a local source name, but it must resolve to the declaration's
identity before object construction and native-boundary checks. The runtime
must not identify a protocol type by an unqualified global name.

The intended semantic key is the defining module identity plus a stable
lexical declaration path, type kind, and canonical generic arguments. The
path is created at the declaration owner, then carried unchanged through
imports and re-exports. A separate validated
artifact snapshot binds that key to source/compiler/ABI fingerprints; a
runtime generation then maps it to one process-local ID. Re-exports carry the
semantic key instead of registering a fresh declaration. Source recompilation
can change an artifact fingerprint without changing semantic identity, while
hot reload can keep two generations distinct. Serialized runtime integers
are never assumed stable across processes. A genuine new declaration named
`Response` in another module remains distinct even if its fields match.
Missing or ambiguous origin metadata is an admission error, not a first-match
lookup.

## Data flow and implementation order

Replace `stableAsyncResponse`'s field assignments with one promotion operation
at the framework/runtime boundary. The operation receives the live response
capability and the already promoted request. On the VM owner thread it reads
the sink status, the application default block from the VM frame context, and
any per-request headers from the sink. It constructs one stable lazy response
whose owned header block applies per-request overrides to defaults, roots the
promoted request, and retains the server/connection identity. A public
aggregate input uses its already materialized fields and the same header
precedence rules. The operation must not expose borrowed `VjPendingRequest`
storage to the continuation.

The native integrated listener needs the same contract using its existing
response lifetime and async reference count; it must retain that lifetime
until the continuation commits or cancels. Both implementations publish the
stable value only after all allocations and ownership transfers succeed.
Failure leaves the original sink ready for one explicit error or cancellation
path. The owning event loop performs the eventual transport commit. No worker
thread mutates the VM aggregate or sink.

The VM currently creates a lazy response using an unqualified public type
lookup and caches that ID. Its JSON terminal accepts only objects with that
ID. The native integrated response factory instead requests the qualified
`vj-express/response` type. A new promotion operation cannot satisfy the VM
terminal if a subsequent `as Response` cast changes its type ID or eagerly
materializes it. Therefore resolve canonical declaration identity and the
typed cast contract before wiring the promoted value into the framework.
The promotion and identity changes form one acceptance unit: neither may be
declared complete until the ordinary async HTTP request passes end to end.

The boundary API should accept the live response and the already promoted
request, and return a stable `Response` or an explicit error. It must not
accept a replacement application-header string as a substitute for the live
response state. The VM implementation copies the default block from its
stack-scoped `VmHttpExecutionContext`, plus the sink's current status and
header mutations, into owned storage. The native implementation retains its
`NativeIntegratedResponseLifetime` and managed request/response roots until
settlement. Both use the existing exactly-once sink commit state machine.
An already stable response should remain stable under promotion; an unrelated
object or expired direct capability must fail without dereferencing it.

The source-lane same-name reproduction is the first identity gate. Repeat it
through a validated linked artifact and native execution before accepting a
fix. Then make imports and re-exports resolve to the defining declaration
key, remap artifact-local IDs once at image load, and remove unqualified
`Request`/`Response` identity handling from casts and HTTP terminal selection.
Implement owned promotion against that identity, replace
both async framework call sites, and remove the copy-and-overwrite path. Run
the real HTTP contract before any performance measurement.

The September 26 nominal fixture now uses valid explicit string conversion.
Its cold VM source path and validated warm linked image report equal IDs for
the defining, direct-import, and re-exported `Response`, and a distinct ID
for the unrelated declaration. Native compilation succeeds, but native
execution reports type ID 15 for all four and fails the distinct-declaration
assertion. Native nominal identity is therefore still an open prerequisite
for the response boundary contract.

## Required evidence

1. Trace direct response construction, middleware mutations, async promotion,
   handler invocation, and terminal commit. Record the owner and lifetime of
   every status/header/local/request field, and prove no state is lost.
2. Add positive and negative VJ-source tests for async response promotion,
   including custom headers, nondefault status, locals, cancellation, error
   commit, and a synchronous route control. Prove VM/native parity.
3. Run the real VJBlog HTTP contract on unchanged linked-image and cold-source
   lanes. Successful and error responses must emit configured security headers
   exactly once, preserve the request ID, and retain correct status/body.
4. Trace the source declaration ID through semantic analysis, IR, linked
   metadata registration, object construction, and terminal dispatch. Record
   where identity 22 diverges from identity 194; add alias and incompatible
   same-name negative tests before changing linker canonicalization.
5. Corrupt a nominal constructor reference and prove ordinary artifact load
   rejects it before entry execution. Verify the switch interpreter, direct
   interpreter, baseline tier, mid-tier, and native constructor paths use the
   same resolved reference, including a freshly materialized lazy body.
6. Rebuild a frozen ordinary-path mixed workload only after the health-route
   filesystem work and response contract are equivalent to Node. Record
   selector, binary, graph, and response validation for each timed run.
