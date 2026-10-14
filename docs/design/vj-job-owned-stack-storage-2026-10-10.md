# Job-owned execution storage contract

Status: selected intervention design; storage foundation under implementation.
No production integration or performance improvement is established.

## Decision and evidence

Real ordinary telemetry execution attributes 58.36% of covered C++ allocation
requests and 85.77–85.78% of requested bytes to call/frame construction. This
selects an ownership intervention for falsifiable measurement, not a proven CPU
fraction. Preserve the exact response/lifecycle contract and accepted baseline.

Lua separates CallInfo metadata from its thread value stack:
https://www.lua.org/source/5.4/lstate.h.html . Go stack copying explicitly adjusts
references: https://go.dev/src/runtime/stack.go . V8 uses compatible frames across
interpreter and Sparkplug: https://v8.dev/blog/sparkplug . Borrow metadata/storage
separation and one root-layout contract. Choose stable segments for the first VJ
implementation to avoid relocation of borrowed component spans; bounded retained
capacity and fragmentation are costs. Do not import dynamic values or assume a
speedup from those implementations.

## Owners and data

A session owns program/layout/heap/task namespaces. Each job owns stable word
segments, frame records, logical call edges, cursor state and suspension records.
Program admission precomputes immutable word/flag/traversal dimensions. A frame
record contains function/layout index, segment coordinate, generation, cursor,
phase, parent and return destination. No per-call shared_ptr frame or registration
owner is required. Growth occurs only before publishing a child. References use
process-unique job identity, logical slot and monotonic generation; exhaustion
fails before wrap. No external observer retains a frame record address.

The storage foundation provides bounded LIFO word reservation with an independent frame-depth limit, stale/foreign
handle rejection and lexical spans. Frame words remain stable across growth. Metadata capacity grows geometrically.
Reserved segment capacity is bounded after each operation; staging a replacement
segment can temporarily coexist with an unused segment until commit.
Initialization/root metadata belongs to the future typed frame owner, not the raw
storage foundation. A failed reservation does not publish a frame, consume a
generation, invalidate a handle or change prior words. Capacity growth without
logical publication may remain reserved after an exception.

## Lifecycle and failure atomicity

Idle -> reserve child -> transfer initialized arguments -> install captures ->
publish child -> execute -> validate return -> publish caller result -> retire
child -> resume caller. A staging reservation is invisible to GC until installed;
caller arguments remain rooted throughout. Failure discards staging without
changing caller receiver or advancing its cursor. Await parks the whole job and
its root owner. Spawn creates a distinct job and rooted argument transfer.

GC freezes the job registry and visits initialized components of every published
record plus in-progress constructions, globals, promoted cells and result owners.
One per-job root registration replaces per-frame intrusive registrations. Root
callbacks cannot grow, pop or invoke user code. Closures retain promoted heap
cells, never word addresses. Native work retains explicit value/resource leases,
not raw frame pointers. Completion verifies job/slot/generation and epoch.

Terminal results move to a separately rooted result owner before the root frame
retires. Callback results use the same publication rule. Cancellation invalidates
notifications first, acknowledges native cleanup ownership, and retires records
deepest first without recursive native calls. Foreign-thread checks precede mutable
state reads. Lexical word borrows cannot overlap growth, retirement, collection,
reentry, a job switch or suspension. Destructor misuse terminates; language-visible
resource exhaustion reports failure at the execution owner.

## Migration and acceptance

1. Implement/test stable bounded storage and generation/borrow invariants.
2. Replace frame vector ownership with job coordinates and admitted layout facts;
   unify activation/call/registration state into job records.
3. Migrate constructors, transfers and root visitation as one boundary, including
   captures, native/reference helpers and dynamic references.
4. Migrate await/spawn/callback/result escapes and retire old owners. No permanent
   adapters, old-object pools, runtime selectors or benchmark-specific paths.
5. Validate recursion, failure injection, overlapping transfers, wide/void values,
   GC, escapes, cancellation, stale notifications and shutdown under sanitizers.
6. Rebuild ordinary source/artifact products and run the unchanged Node comparison.
   CPU, startup, throughput, p95 and memory remain independent gates. Reject the
   intervention if net gains fail; counts alone are not performance acceptance.

This is core backend/automation execution work. One explicit owner simplifies
agent reasoning about lifetimes, while handles/root and failure protocols add
complexity. No source syntax, Rust changes or platform feature is selected.

## Storage foundation checkpoint

`ComponentJobStorage` now implements stable word segments, process-unique owner
identities, monotonic generation handles, bounded frame depth and capacity,
geometric metadata growth and exclusive lexical word access. Normal and
ASan/UBSan checks pass, including deterministic allocation failure at initial
allocation stages and growth failure preserving a live frame. Foreign-thread
operations and stale/foreign handles are rejected. The registered CMake/CTest
target passes in the typed-slot configuration with explicit Threads linkage.

[Failure and sanitizer checks](../plan/evidence/job-storage-failure-gates-1791600523473414000/validation.json),
[registered target](../plan/evidence/job-storage-cmake-qualified-1791600589039100000/validation.json).
The first standalone configure selected the LLVM-dependent default without a
configured LLVM package; that failed attempt is retained. The qualified configure
selects the intended typed-slot scope. This does not change the product default.

Typed frame/root integration, call transfer publication, escapes and scheduler
lifecycle migration remain pending. The storage foundation is not yet used by
ordinary product execution and establishes no benchmark improvement.

## Admitted storage dimensions

Move component/flag/traversal dimensions into immutable ComponentFrameLayout at
freeze. The same descriptor feeds existing frame spans and future job slices;
there is no parallel representation or product selector. This eliminates repeated
range scans and dimension arithmetic during frame construction. Expected metric:
less frame-construction CPU; magnitude unknown until full workload measurement.
Initialization, exact type identities and complete result transfers remain the
same. This prerequisite does not by itself retire old ownership objects.

### Admitted dimension implementation checkpoint

Frame construction now consumes the immutable storage descriptor produced during
layout freeze. The per-activation range/depth scan and dimension arithmetic have
been removed. One descriptor defines components, staging, flag packing and
traversal spans, including holes and empty functions.

Six normal and six ASan/UBSan gates pass: frame, call, activation, spawn, callback
and job storage. JUnit verifies the exact population with no skips. C++ review
approved dimensions and bounds. The first build exposed a callback test's missing
SQLite connection implementation/link owner; its CMake dependency was corrected
and the complete population passed. Failed commands remain retained.
[Qualified gates](../plan/evidence/admitted-frame-storage-qualified-1791600854463265000/validation.json).

Ordinary CLI and performance requalification for these source bytes remain
pending. Historical uninstrumented ratios describe the preceding product
generation, not this change. Job ownership/root integration is still incomplete.

## Transfer and enumeration borrow boundary

Argument/result transfer authenticates both handles before opening one lexical
job borrow. It receives two spans without constructing temporary vectors or
allocating an authority object. Equal handles intentionally alias; typed transfer
must retain overlap-safe staging. No mutation to frame membership is permitted
until the callback exits, including exception unwind.

Collection enumerates all published storage records under one frozen borrow,
passing a fresh handle and a const word span per record. Enumeration performs no
allocation and can stop on visitor failure. The storage primitive does not infer
which words are roots: typed layout, initialized flags and promoted cells remain
the future job-frame owner's responsibility. Collection must begin with no other
word borrow, and enumeration cannot reenter execution, grow/pop, or suspend.
This replaces the need to collect through nested per-frame mutable borrows.

## Transfer/visitation and ordinary product checkpoint

One lexical paired borrow now authenticates both handles and supplies alias-aware
spans without allocating temporary carriers. Whole-stack visitation holds one
borrow and supplies const spans; failures and exceptions restore exclusivity.
Normal and ASan/UBSan registered storage tests pass, including allocation rejection
around pair/traversal callbacks. C++ review approved this foundation boundary.
[Gate evidence](../plan/evidence/job-storage-transfer-visitation-1791601173425953000/validation.json).

The current ordinary ReleaseFast product rebuilt successfully. Fifteen inherited
source/build/artifact commands passed with matching application output, and the
uncalled-body gate produced the exact return-type error before effects. Fixtures
and inherited commands are authenticated.
[Product qualification](../plan/evidence/job-stack-prerequisite-cli-1791601271448808000/validation.json).

This establishes product correctness for admitted dimensions, not job-root owner
integration. The rebuilt binary remains retained for uninstrumented workload
requalification before migration. Storage-test products were released; evidence
is retained. Performance of this product generation remains unknown.

## Uninstrumented prerequisite acquisition

Three 15-second rounds per ordinary source/artifact/Node lane completed, with
1,650,995 independently replayed valid load responses and sealed custody. Source
CPU median is 0.205407 ms/valid (0.205356–0.207418), paired Node median ratio
7.2007. Paired p95 ratio is 4.2844 and observed throughput ratio 0.1758.
[Full comparison](../plan/evidence/admitted-frame-performance-stage-1791601659068706000/derived-comparison.json).

The source CPU median fell 1.83% across acquisitions; Node fell 1.73%. Without an
interleaved generation control, no causal improvement is established. The
relative gap remains essentially unchanged. Keep immutable dimensions as the
shared layout contract, but do not continue local layout tuning as a substitute
for replacing split call ownership. The new storage/borrow primitives remain
unintegrated; typed roots and escaped results are the next owning boundary.

## Typed job frame owner boundary

ComponentJobFrames owns segmented storage plus geometrically grown frame metadata.
Each record pins its immutable layout and uses the storage generation handle; it
has no independent frame, root-registration, call or activation control block.
One retained reference namespace and one traversal workspace belong to the job.
This first owner implements typed publication, lexical reads, LIFO retirement and
a job-wide RootSource. Scheduler cursors, call edges, promoted locals and escaped
results are migration work, not implied coverage of this owner.

Reserve metadata and traversal capacity before storage publication. Clear only
value/destination flags on reused slices; old payload bytes are never roots or
readable without initialized flags. Publication copies to the frame staging range,
validates complete typed payloads and references using the retained namespace,
then commits words and initialization. Failure preserves the previous value.

Enumeration freezes all record membership and exposes only initialized values.
It walks discriminated shapes with job-owned preallocated scratch and reports
references through one job provider. No allocation or execution reentry is
permitted. Sink failure or exceptions release both typed-owner and storage guards.
Foreign threads and stale/foreign handles are rejected before mutable access.
This is an internal runtime owner, not a new language feature or platform API.

Typed parallel transfer authenticates both handles in one borrow, checks source
initialization and exact canonical shape identity, and uses the destination's
already reserved staging/bitmap ranges. Every source is staged before visible
writes, including same-frame swaps. Duplicate destinations and incompatible or
uninitialized sources fail without changing published components. The common
parameter/transfer maps live independently of legacy frame ownership.

## Typed owner implementation checkpoint

ComponentJobFrames now owns typed segmented frame records, staged publication,
lexical reads, simultaneous typed transfers and one RootSource. A CollectionLease
blocks execution/membership changes through the complete trace/sweep interval,
while allowing nonreentrant root enumeration. Immutable reference namespaces and
transfer maps were separated from old frame ownership, with unchanged definitions.

Seven normal and seven ASan/UBSan gates pass for shared-header regressions and the
new owner. Subsequent changes only to the new owner/test added five deterministic
initial allocation failures and live-segment growth failure; targeted normal and
ASan/UBSan owner gates pass. Exact source coverage is reconciled in the receipt.
[Coverage](../plan/evidence/typed-job-owner-failure-1791603642457462000/coverage-reconciliation.json).

Tests cover real ValueStore retention/reclamation, inactive optional payloads,
uninitialized/hole/Bool rejection, failed/throwing publication, stale and foreign
handles, slice reuse, sink failure/exception, thread affinity, overlap-safe swaps,
cross-frame/zero-width initialization and successful transfer with ordinary C++
allocation disabled. Generated test products were retired; source/logs remain.

This owner is not used by ordinary product execution yet. Scheduler cursor/call
edges, promoted cells, native helper borrows, await/spawn/callback and result
escapes must migrate before retiring old production ownership. Existing benchmark
ratios describe the preceding product; no performance benefit is assigned here.

## Inline synchronous call lifecycle

Store call phase, monotonic issuer epoch and optional incoming edge directly in
the job's frame record. The edge retains immutable admitted site/target maps and
a parent generation handle; it is not a separately allocated call owner. Call
metadata depends only on frozen layout/transfer contracts, not legacy frames.

Entry requires the deepest Running caller and its exact frozen site/target.
Reserve a child, transfer initialized arguments without building a temporary map,
then invalidate the caller receiver and publish the incoming edge/Calling phase.
Failure before that publication discards the child and preserves the caller.
Return authenticates the incoming generation/epoch, validates its required carrier
and exact result shape, publishes the receiver, and only then retires the child
and resumes the parent. Even discarded and zero-width results require initialized
values; void return requires no carrier.

Cancellation preflights the subtree and retires deepest first without native
recursion. Callers become Failed, not executable after cancellation. Incoming
call frames cannot be retired through ordinary pop; only return/cancellation can
acknowledge them. Native cleanup/suspension/captures/result escape remain future
integration gates, so this boundary cannot select a partial product runtime.

### Inline call foundation checkpoint

The job now owns synchronous entry, argument staging, receiver invalidation,
exact initialized result publication, frame retirement and subtree cancellation.
Call edges retain immutable maps inside frame records; no independently allocated
call or activation owner is introduced. Warm entry/return tests disable ordinary
C++ allocation. This is a mechanism check, not a benchmark or CPU attribution.

[Exact-source gate receipt](../plan/evidence/inline-job-call-accepted-gates-1791604866529565000/validation.json)
records eight normal and eight ASan/UBSan test executables, authenticated source
copies and complete process/log retirement. Leak detection was disabled on macOS;
no leak-detection result is claimed. Review accepted the source and harness.

Tests include failed entry with uninitialized arguments, bounded storage exhaustion
and allocation failure preserving caller values/depth; foreign/stale handles;
nested cancellation; void, discarded, wrong-type, uninitialized and zero-width
results; and real ValueStore GC retention across argument/return handoff followed
by reclamation. The call metadata header no longer depends on legacy frames.
Generated test products were released after archival and final acceptance.

Completion is manually driven in this foundation. It does not authenticate that
an admitted body actually executed its Return terminator. The next execution-owner
migration must bind immutable program/function identity, cursor and pending call
instruction to each frame record, authenticate Return before completion, and
preserve phi/root-map, helper, closure, task and cancellation contracts. The owner
is not connected to ordinary product execution. No current performance result,
product switch, obsolete-owner retirement or overall-goal acceptance follows from
these component gates.

## Admitted execution cursor migration

Bind a frame record once to an immutable CheckedComponentProgram and exact
function layout. Keep block, predecessor, instruction, entered/returned and
pending boundary state inline. Execute scalar/local/phi/control work within one
lexical storage borrow, without allocating an activation. Managed direct calls
must match the cursor's frozen pending instruction; child binding is published
atomically with the call edge. Completion of a bound child requires its actual
Return terminator and exact returned value, then advances the waiting parent.

A quantum counts instruction/control transitions and yields with a resumable
cursor. Unsupported effects become explicit pending boundaries; they are not
silently skipped or routed to a scalar fallback. External effect acknowledgement,
indirect closures, async suspension and native helper integration remain required
before this execution owner can replace the production scheduler. Public raw
frame operations remain foundation tooling; they cannot advance or complete a
bound execution cursor by inventing a returned value. GC liveness pruning will
use the same admitted cursor/root maps before product integration.

### Mature execution-state mechanisms

Reviewed official sources on 2026-10-10. V8's
[Sparkplug design](https://v8.dev/blog/sparkplug) describes frame-resident virtual
registers, bytecode identity and position, with compatible baseline frames. This
reduces state translation and supports shared tooling; it does not remove
interpreter dispatch cost. Lua 5.4.9's
[CallInfo definition](https://www.lua.org/source/5.4/lstate.h.html) keeps function
stack bounds, call links, saved instruction position and continuation/status
metadata together. Its cleanup/yield rules are language-specific.

VJ adopts co-located frame/cursor/call state and immutable admitted code identity.
It uses generation handles instead of retaining raw vector-record pointers across
stack growth. The cost is larger frame metadata and explicit cursor/root/effect
invariants. Neither source supplies a VJ speedup estimate. Baseline/native helper
integration must preserve this ownership boundary and pass ordinary-workload
gates; the current scalar executor is migration correctness infrastructure, not
a newly qualified production execution tier.

### Admitted cursor checkpoint

Inline execution binding and scalar/local/parallel-phi/control execution are now
implemented. Bound direct calls authenticate the pending admitted site and target,
automatically bind the child body and require the executed Return/result before
completion. All public publication/transfer into bound execution is denied.
Callback exceptions release lexical borrows and mark the cursor terminally Failed;
partial execution is not retried. Cancellation makes waiting callers non-resumable.

[Exact-source validation](../plan/evidence/job-execution-gates-1791605288405300000/validation.json)
passes nine normal and nine ASan/UBSan test executables. New admitted-body tests
cover direct call/return, quantum-one branch/loop restoration, simultaneous cyclic
phi swaps, execution with ordinary allocation disabled, foreign binding,
uninitialized return, validator exceptions and bound-call cancellation. Source and
harness reviews accepted. Generated products were retired; source/logs remain.
Leak detection was disabled on macOS. This does not qualify native execution,
effects, task suspension, public product behavior or performance.

The next boundary is cursor-based live-root pruning followed by shared native
helper/baseline invocation and task/result lifecycle migration. Unsupported effect,
indirect and await boundaries remain pending; no completion path or product
selector is supplied for incomplete execution. The previous product benchmark
remains historical baseline evidence for that generation only.

## Cursor-owned root pruning

Collection acquisition first validates all bound, non-failed cursor root-map
selections, then clears initialization flags outside those live sets without
allocating. Select predecessor-specific incoming roots before phi entry and the
instruction/terminator `before` set after entry. Calling/pending and returned
frames use their current admitted positions; returned values remain roots until
publication/retirement. Failed frames retain roots conservatively until cleanup.
Unbound foundation frames retain all initialized values.

Perform pruning inside collection lease acquisition before freezing trace/sweep,
so callers cannot accidentally omit it. Never prune during execution, nested
collection or foreign-thread access. Invalid metadata rejects collection before
any flags change. Verify real managed-reference reclamation, live parameter and
return preservation, phi/control execution after pruning, pending-call roots and
allocation-disabled acquisition. No product or performance claim follows until
native helpers, task/result lifecycle and ordinary execution are migrated.

### Phi-edge liveness root cause

The collection-at-every-quantum loop fixture exposed an analysis defect: deleting
a phi destination after adding another phi's incoming use can erase a value still
needed for a cyclic swap. Fix the analysis owner, not the collector or interpreter:
compute `edgeLive = (successorIn - allPhiDefinitions) union predecessorPhiUses`.
The two phases must not interleave. The official
[LLVM phi contract](https://llvm.org/docs/LangRef.html#phi-instruction) assigns
incoming uses to predecessor edges; the set equation above is VJ's dataflow
application of that contract. Both the direct root-analysis test and actual
quantum-one execution test now cover simultaneous swaps.

The isolated diagnostic reconstructs the previous interleaved algorithm in one
shadow header and requires the exact cyclic-phi assertion to fail. It is mechanism
regression evidence, not an authenticated old-product benchmark. Native helpers,
task roots and ordinary product acceptance remain separate gates.

### Cursor/GC checkpoint

CollectionLease now preflights every bound live cursor map and automatically prunes
dead initialization flags before freezing trace/sweep. Unbound and failed frames
remain conservative. Root analysis now processes simultaneous phi definitions
before predecessor uses, fixing cyclic-swap input loss at its owning boundary.

[Exact-source gates](../plan/evidence/job-cursor-gc-gates-1791605761114523000/validation.json)
pass eleven normal and eleven ASan/UBSan executables. Authenticated reconstruction
of the previous phi algorithm fails the exact backedge assertion as expected;
this is an isolated mechanism diagnostic, not an old-product result. Actual
quantum-one loops collect before every step. Real ValueStore tests prove dead-local
reclamation and live argument/return retention before and during a pending call,
in the child Return state, after result publication, and until final retirement.
Collection acquisition also succeeds with ordinary C++ allocation disabled.

Source/harness reviews accepted; generated products were retired after source/log
archival. Leak detection was disabled on macOS. Common liveness analysis changed,
so ordinary-product correctness and performance require fresh qualification. Job
execution is still unintegrated; native/baseline helpers, indirect/async boundaries,
captures and task/result escapes remain migration requirements.

## Native catalog and invocation ownership

A job pins one immutable admitted program and optional generated code catalog.
Frame cursors reference those job-owned catalogs without per-call shared ownership
increments. Once bound, the job cannot switch program/code generations; later
root bindings and synchronous children inherit the same catalog. A code catalog
must belong to the exact admitted program before any binding is published.

Native advance borrows the deepest frame's stable segment once. Project its words,
initialization flags and reserved staging directly into the internal machine ABI;
keep helper context and exception storage lexical. Reference publication and
parallel phi transfer validate/commit through that same borrow. Catch all helper
exceptions before returning to generated code and rethrow only after native return
and borrow release, leaving the cursor Failed. Collection/reentry/job growth is
excluded throughout invocation. The generated cursor and budget feed the same
admitted boundary dispatch used by reference execution.

Synchronous aggregate/String helpers still require shared typed operation migration;
unsupported helpers return explicit Handoff, without constructing old registered
frames or activation adapters. This subset must not select a production runtime.
Verify real emitted code, exact catalog rejection, inherited calls, cyclic phi/GC,
allocation-disabled execution and exception containment under normal/sanitized
builds before extending the helper boundary.

### Native invocation checkpoint

The job now pins one program and optional native catalog. Inline cursors hold raw
program references under that retained job owner; roots and synchronous children
inherit the catalog without per-call catalog ownership. Foreign or different code
generations cannot replace a bound job's catalog. Native advance directly borrows
job words/flags/staging, authenticates phi maps, contains helper exceptions until
machine return, and shares cursor/budget boundary dispatch with reference advance.
Shared synchronous aggregate/String operations remain explicit Handoff.

[Final exact-source gates](../plan/evidence/job-native-accepted-gates-1791606762668177000/validation.json)
pass fifteen normal and fifteen ASan/UBSan executables on macOS ARM64, including
actual generated execution and generated real-ValueStore GC. Gates cover inherited
calls, Return proof, cyclic phi with collection, allocation-disabled execution,
foreign/same-program catalog rejection, dead-local reclamation, pending caller and
child/result roots, exceptions and existing baseline/code-memory regressions.
ASan/UBSan instrument C++ hosts/helpers, not dynamically emitted instructions;
leak detection was disabled. Source and harness reviews accepted.

The first acquisition retained a direct-code-memory test build failure caused by
an ambiguous Function alias. Renaming that test pointer type to GeneratedEntry
fixed the owning test boundary. The complete matrix was rebuilt/rerun, and all
failed/successful evidence remains. Generated products were retired after final
acceptance. This owner is still outside ordinary product execution, with no new
performance result. Shared helper, indirect/capture/async/task/result migration
and complete ordinary-workload qualification remain required before replacement.

## Shared lexical value access for runtime kernels

Extract typed value access from the old frame's nested ExecutionBorrow into one
storage-independent lexical ComponentValueAccess. Its private constructors admit
only frame/job owners, with frozen layout/reference identity, bounded word/flag
and scratch spans, optional promoted-cell exclusions and mutation epochs. Preserve
full producer validation and exact canonical projection checks. Both owners use
that one access implementation; do not build a registered old frame around job
storage. Raw native projection remains confined to the same invocation borrow.

Aggregate and String kernels accept the concrete lexical access type. Bind their
program, heap and reference authority once to the job before execution; reference
and generated operation dispatch share these kernels. Kernel scratch remains
session-owned and serialized. Unsupported allocating/effect/indirect/task contracts
remain explicit until their own gates pass. Validate existing semantic/projection
contracts and actual job kernel execution before retiring the replaced binding.

### Allocating kernel boundary: next migration contract

Proposed, not implemented or performance-qualified. Heap allocation and collection
are separate operations in ComponentHeap. A job must finish its lexical value
borrow before collection; stable heap-entry addresses do not permit views to
survive a collection. Collection must freeze both the job roots and the shared
ConstructionRoots domain and enumerate the global chain exactly once.

The session should service allocation debt at an explicit execution boundary,
then reacquire the pending instruction and its typed operands. Allocating kernels
must publish a completely validated result before advancing the cursor, with no
collection, callback, suspension or reentry between borrowing operands and result
publication. Failure leaves the cursor pending or marks the job failed according
to its existing failure contract; it must never silently replay observable work.
A capacity failure requires bounded collection/retry before invoking the kernel,
not a registered legacy-frame adapter. This boundary needs forced collection,
rooted input/result, stale-view, failure and reference/native parity gates before
ordinary product integration. CPU and startup benefit remain unknown until the
complete application is measured through ordinary product execution.

Source audit caveat: ComponentHeap::allocation_blocked only tests whether one
entry can be published. It does not reserve enough entries for a multi-allocation
kernel. Such a kernel needs an explicit capacity contract or a transaction that
roots intermediates; a single boolean precheck is insufficient. ComponentCollector
also requires joint task/environment owners for managed Task and closure edges.
Standalone heap collection is valid only for the already established heap-only
scope and must not become the production collector for those richer values.

### Multi-entry String allocation findings

Current source evidence: StringHostSplit publishes one String per part and then
one Array. Therefore the required heap entry count is the number of parts plus
one, not one. With an empty delimiter the part count follows Unicode scalars;
with a nonempty delimiter it includes the final part. A capacity plan must use
exactly the same split semantics and guard arithmetic/resource limits. Current
make_string/make_array do not collect internally, so intermediate handles are
safe only while the entire kernel remains noncollecting. A failed partial split
may leave unreachable entries until the next collection; success-only cursor
advancement and a bounded failure contract are required.

[V8 handles](https://chromium.googlesource.com/v8/v8/+/refs/heads/lkgr/docs/heap/handles.md)
protect native references across collection using indirect slots or direct-handle
stack scanning. [V8 embedding scopes](https://v8.dev/docs/embed) describe scoped
roots and result escape. The reusable mechanism is explicit native-root lifetime,
not copying V8 pointer representation. For VJ, bounded noncollecting kernels with
collection between borrows avoid a root allocation for every primitive; kernels
that must collect internally require a scoped intermediate-root owner. This is
a design comparison, not an implemented capacity plan or measured speedup.

### Shared kernel correctness checkpoint

[Corrected exact-source acquisition](../plan/evidence/job-shared-kernel-corrected-gates-1791608608773522000/validation.json)
passed nineteen normal and nineteen ASan/UBSan executables. This includes actual
reference/generated String and variant kernels, global literal retention under
joint root freeze, repeated roots, empty native-frame ABI, and existing frame,
call, activation, synchronous owner, String and code-memory regressions. The
failed predecessor is retained. The empty-Void fixture now declares Void in its
descriptor and uses UINT32_MAX for the Return no-value sentinel; admission was
not relaxed. C++ review accepted the correction. Sanitizers instrument hosts and
helpers, not generated instructions; leak detection was disabled.

Source and copied bytes were authenticated. Generated products were retired
only after both acquisition and open-handle checks completed; the retirement
receipt preserves binary identities and records 362,441,585 released bytes.
Allocating kernels and ordinary product integration remain pending; this
checkpoint provides no startup or sustained-performance claim.

### Capacity preflight implementation candidate

ComponentHeap now exposes available_entries as an owner-thread checked snapshot
of reusable slots plus unused catalogue capacity. Exhausted-generation slots do
not count. This is not a reservation; serialized noncollecting kernel invocation
must exclude reentry. String split uses one shared segmentation traversal for
counting and construction, rejects insufficient entries before publishing parts,
checks array component limits, then reserves temporary handle storage. Counting
adds a traversal; no performance improvement is claimed. Host allocation failure
can still leave unreachable entries for later collection; capacity rejection
publishes none. Exact-capacity and short-by-one correctness gates are pending.

### Pending allocating operation completion contract

The new job currently stops allocating kernels as Action::Effect with an admitted
instruction index. Completion must authenticate the deepest Running record,
its pending Effect, exact frozen operation address and bound kernel authority.
It must reject async, indirect, shared-cell and external host effects at this
boundary; those retain their separate lifecycle contracts. No caller-supplied
result buffer or legacy activation should substitute for executing that operation.

Before borrowing storage for completion, the session may service allocation debt
with the existing root maps and joint root freeze. Collection cannot occur while
ComponentValueAccess exists. Reacquire operation operands after collection,
preflight complete capacity, compute without collection/reentry, validate and
publish the result, then increment the cursor and clear pending. On failure,
mark the job Failed and preserve its conservative roots for cleanup; never
advance or automatically replay the operation. Host OOM remains distinct from
admitted heap capacity exhaustion.

Required gates include no completion before Effect, wrong/dead/parent handle,
repeated completion, result retained through immediate GC, dead input reclamation,
rooted literal preservation, split exact/insufficient capacity, host allocation
failure, and equal reference/generated cursor behavior. Task/closure-rich values
need their joint collector owner before expanding this heap-only scope.

Completion status must distinguish a preflight capacity miss from a kernel failure.
A preflight miss has performed no publications and leaves Effect pending. The
session can end all borrows, collect once, then recompute demand from rooted
operands. A second miss is a bounded capacity failure. Once computation starts,
any failure marks the job Failed; it cannot trigger an implicit replay. Demand
must come from the admitted kernel and current operands, never caller-supplied
estimates or parsing error strings. This distinction is required before allocating
kernels are enabled in the new job owner.

### Capacity checkpoint

[Exact-source capacity gates](../plan/evidence/job-capacity-gates-1791609042909736000/validation.json) passed twenty normal and twenty ASan/UBSan executables. Source copies were authenticated and generated products retired. C++ review accepted capacity arithmetic and shared segmentation. Host OOM rollback remains unimplemented. Pending allocating-operation completion and product integration remain required. No performance result is inferred.

### Allocating completion implementation candidate

complete_allocating_kernel authenticates the deepest Running pending Effect and
its exact frozen operation. It computes heap entry demand through a lexical access;
String split demand shares segmentation with construction. Capacity miss returns
NeedsCollection without publication or cursor change. The caller can release all
borrows, jointly freeze roots, collect, and retry once. Actual computation remains
noncollecting. Success validates/publishes then advances and clears pending;
computation or inspection failure marks Failed. Exceptions mark Failed and propagate
after lexical guards unwind. Only admitted allocating String/Array kernels enter;
external host, async, indirect and shared-cell effects are excluded. This is an
implementation candidate awaiting review and exact-source gates, not product
integration or measured performance. Session-enforced one-retry policy and broader
failure/capacity gates remain required.

Review correction: the pending cursor now owns a single capacity retry bit.
First capacity miss returns NeedsCollection; a second miss marks Failed with
terminal exhaustion. Success resets the bit. Callers cannot cause an unbounded
retry loop by repeatedly completing the same Effect. A permanently full live
heap fixture checks that collection retains its literal and the second attempt
fails. The initial unbounded candidate acquisition was cancelled through its
owned process; terminal cancellation and group/log retirement are retained.

Bounded candidate passed twenty normal and twenty ASan/UBSan gates with source
copy authentication. Product directories remain owned for the failure expansion.
New job fixtures now inject host OOM during completion and use split demand larger
than total heap capacity, verifying failed advance and uninitialized destination.
OOM also checks the rooted input remains valid. These expanded gates are pending;
invalid-array and full product acceptance remain outstanding.

String failure expansion passed twenty normal and twenty ASan/UBSan executables,
including OOM and split demand exceeding total capacity. Source archive copies
were authenticated. The next fixture adds fixed/dynamic array out-of-bounds
updates through the new job owner, destination/capacity preservation and original
array survival through collection after failure. Those new gates remain pending.

## Module state migration proposal

Current source: ComponentGlobalState::create allocates/registers a ComponentFrame
for module globals. Its load path creates ValueConstruction, writes a complete
value, then asks an activation to complete. This is an ownership/data-flow finding,
not an exclusive CPU attribution or measured speedup.

The replacement should retain one program-bound module storage owner for the
session, separate from task call stacks. Global slots start uninitialized and
initializers publish complete canonical values. Loads/stores authenticate exact
program, global index and canonical source/destination shape; they use bounded
lexical copies with full dynamic reference validation. They must not allocate a
ValueConstruction or register a temporary frame per load. Preserve initialization
order, uninitialized-global rejection and failure-before-publication semantics.

Persistent module roots must be enumerated exactly once alongside all jobs,
literals, tasks and environments; all corresponding owners must freeze before
collection. State destruction requires no outstanding borrows. Pending job
completion must advance only after successful load/store. Do not expose an old
ComponentActivation adapter around job storage. First establish reference/native,
repeated-root, GC-retention, foreign-owner, initialization and failure gates before
selecting this owner in product execution. Host effects and captured cells remain
separate boundaries. This proposal does not claim implemented module migration.

### Allocating operation correctness checkpoint

[Final exact-source gates](../plan/evidence/job-array-failure-gates-1791610300168936000/validation.json)
passed twenty normal and twenty ASan/UBSan executables. Coverage includes actual
reference/generated allocating completion, capacity retry and terminal exhaustion,
OOM failure, oversized split with no partial publication, dynamic/fixed array
invalid updates, unpublished destinations and input/result survival through joint
collection. Fixed-length construction mismatch remains a separate gate. C++
review accepted these changes. Source copies were authenticated and generated
products retired; the initial cancelled candidate and intermediate gates remain.
Sanitizers cover hosts/helpers, not emitted instructions; leak detection was off.
This does not establish full runtime/product integration or measured performance.

### Module storage implementation candidate

ComponentModuleState now retains program-bound typed words, initialized flags and
bounded validation scratch for the session. Global transfer authenticates canonical
slot identity and full dynamic references through shared ComponentValueAccess,
with no temporary ValueConstruction or registered frame. Job binding is one-time
and global completion authenticates the actual deepest pending Effect; success
advances once, failure marks Failed. Collection requires a module freeze and
traces every initialized persistent slot. The runtime must include this root
chain exactly once in joint collection. Candidate tests cover uninitialized load,
unique module-only String retention after job retirement, repeated-root loads,
nonallocating load/store and reference/generated parity. Full session selection,
initializer orchestration and broader lifecycle gates remain pending.

Module candidate review correction: initialize writer parameters on an unbound
pushed frame before bind_execution. Bound-frame publication remains forbidden.
Module construction rejects incomplete reference authority and unsupported scalar
ABI initial values rather than silently treating them as uninitialized. Current
checked-table admission already rejects those initial values; the module boundary
also states its typed initializer contract. The initial candidate acquisition was
cancelled and retained before correction; process/log retirement was confirmed.

## Host boundary migration findings and contract

Current ComponentHostExecutor::bind authenticates source host signatures and builds
session bindings. complete requires ComponentActivation plus a registered frame,
rechecks operand/result binding and often creates ValueConstruction for an
immediate result (native function IDs, directories, clocks and database submission).
These are source-level data-flow findings; their exclusive CPU cost is unknown.

The replacement must separate a program-bound immutable host catalogue from
serialized services and job completion. Resolve direct instruction signatures
before runtime invocation. At invocation authenticate the exact pending instruction
and bound catalogue; dynamically validate reference arguments while borrowing job
storage. Immediate results publish directly into the typed destination. Void effects
must finish exactly once before cursor advancement. Failure after observable work
must terminate the job, never initiate a capacity-driven replay.

Asynchronous services cannot retain job spans or heap-issued views. Submission
must own/copy necessary inputs before returning, issue a managed Task identity,
and hold completed results through an explicit result-root owner until consumed.
That escape lifetime can require storage; it is distinct from allocating a
transaction around every immediate instruction. Preserve native cancellation,
resource release, notification ownership and bounded admission. No temporary
ComponentActivation or RegisteredComponentFrame adapter around a new job is an
acceptable production migration. Task/environment/root integration must precede
selecting async host calls. Full application correctness and ordinary-path paired
performance remain the final gates; this proposal is not a host implementation.

## Task result ownership audit

ComponentTaskStore already separates managed Task nodes from registered activation
frames. Its resolver authenticates owner thread, exact Task generation, pending
state, reference authority and canonical completion type. Settlement seals an
owned result before the terminal state and notification. borrow_result holds the
store guard while lending that immutable result. These mechanisms fit result
escape lifetime and should be evaluated independently of the retired activation
adapter. They do not require recreating an old frame around job storage.

The missing new-job contract is an authenticated Await issuer tied to a pending
cursor, job/frame generation, Task identity and notification token. Completion
must validate that issuer and the actual terminal Task state, publish directly
into the admitted resume destination, consume the issuer once, and only then
resume. Pending/rejected/cancelled states have distinct outcomes. Active jobs and
external producers must root Tasks separately; the resolver itself is weak and
cannot stand in for scheduler roots. Joint collection must trace owned results,
module state and all job stacks under their freezes. Session teardown must cancel
waiters/producers before destroying managed domains. These are source findings
and proposed migration requirements, not implemented Await or product acceptance.

Corrected module candidate passed twenty-one normal and twenty-one ASan/UBSan
executables with source authentication. Additional authority/freeze fixtures now
reject invalid validators, foreign reference owners and unleased root enumeration.
A frozen module rejects transfer, keeps its persistent root through collection,
and a fresh reader succeeds after failed-reader cleanup. These extra gates are
pending; session module singleton and joint root inclusion remain integration work.

### Module state correctness checkpoint

[Final module gates](../plan/evidence/job-module-final-gates-1791611207873407000/validation.json)
passed twenty-one normal and twenty-one ASan/UBSan executables, including actual
reference/generated global transfer, uninitialized rejection, nonallocating
load/store, module-only root retention after job retirement, foreign reference
rejection, invalid validator rejection and frozen-transfer/unleased-root rejection.
C++ review accepted corrections. Source archives were authenticated; generated
products retired. Cancelled initial candidate and const-validator fixture compile
failure remain retained. Sanitizers cover C++ hosts/helpers, not emitted code;
leak detection was disabled. Initializer orchestration, singleton/root-chain
integration, Await/capture/native host/result lifecycle and complete product
qualification remain pending. This checkpoint does not measure performance.

## Inline Await implementation candidate

The job pins one exact Task store and keeps Task/notification in its pending cursor,
without allocating an Await wrapper or retaining an old registered activation.
Frame generation plus exact retained token identity authenticate issuance and
completion. Completion requires a dequeued token and independently checks terminal
Task state, then validates/publishes directly and enters the admitted resume block
past ResumeValue. Rejection/cancellation fail the cursor. Explicit wait cancellation
and retirement cancel the notification even when the scheduler retains a token;
they do not cancel a shared producer Task. No Task or heap collection can occur
inside the lexical resume publication.

[Rust Future polling](https://doc.rust-lang.org/stable/core/future/trait.Future.html)
separates scheduling wakeups from result readiness and discourages tight polling.
VJ applies that distinction through notification admission plus Task-state checking;
it does not copy Rust's pinned Future representation. Backend/automation benefit
is explicit async lifetime and direct publication; agent repair benefits from
pending/terminal states and replay rejection. Placement is runtime core. Added
complexity is one inline optional waiting record and cancellation contract per
cursor, with joint root orchestration still owned by the future session driver.

Candidate String/Void tests cover fulfilled/rejected/cancelled Tasks, cancellation
of a waiter followed by producer completion, repeated issue/completion rejection,
joint GC before/after resume and allocation-disabled successful completion in
reference and generated execution. Source review and exact-source gates are
pending. Scheduler/root/producers/capture/host integration and performance remain
unqualified; this is not a product execution switch.

Await candidate correction: an execution record with an inline noncopyable waiter
cannot be assigned through optional. Fresh call-child records now construct
execution in place; no copyable Await owner or adapter was introduced. The failed
build acquisition is retained. Expanded gates collect immediately after resume
publication and before next advance, verify the awaited Task can be reclaimed
while its published result survives, exercise two-word record results, and revisit
one static Suspend site while rejecting old notifications. These gates remain
pending; their success cannot be assumed from source review.

## Async producer and result handoff contract

A spawned language invocation requires a separate job and one inline producer
record, not a registered caller/callee transaction. Authenticate the parent's
actual pending async call, exact target/signature and canonical argument map.
Prepare the child storage and Task publication while parent/child borrows exclude
collection. Copy complete arguments before publishing the Task receiver. Only
then advance the parent and admit the child to the runnable queue. Before commit,
failure must leave parent cursor/destination unchanged and cancel the unpublished
Task; neither native effects nor child execution may have started.

The child producer record roots its Task independently of the caller, including
when the caller discards the Task. Resolver weak ownership alone is insufficient.
The scheduler includes that producer root in joint collection until retirement,
covering settlement and consumer handoff.
A child Return must authenticate the actual returned frame and canonical declared
completion type, seal one escaping owned result into Task storage, and settle once
before retiring child words. That result owns the lifetime beyond the stack; it
must not keep the retired frame alive. A result construction at this escape boundary
is distinct from a temporary construction for every immediate instruction.

Failure/cancellation must terminate the producer, cancel its waits, release task
roots after settlement and retirement/consumer handoff, and prevent duplicate completion. Session shutdown owns
producer cancellation before domain destruction. Required gates: GC between
commit/execution/settlement, discarded receiver, String/record/Void results,
parent/child failures and OOM, foreign target/reference owners, repeated settlement,
notification teardown and reference/generated parity. This is a proposed contract;
spawn/scheduler/product integration and its performance are not implemented here.

### Await correctness checkpoint

[Corrected exact-source gates](../plan/evidence/job-await-corrected-gates-1791611786939212000/validation.json)
passed twenty-four normal and twenty-four ASan/UBSan executables. New reference
and generated job tests cover String/Void/two-word record results, terminal Task
states, waiter cancellation followed by producer completion, immediate post-resume
GC with obsolete Task reclamation, same-static-site repeated suspension, stale
notification rejection and allocation-disabled successful publication. C++ review
accepted source and gates. The initial noncopyable-execution assignment build
failure remains retained; fresh child execution now constructs in place. Source
archives were authenticated and products retired. Sanitizers instrument C++ hosts
and helpers, not emitted instructions; leak detection was disabled. Scheduler,
async producer, capture/native host/result orchestration and ordinary product
qualification remain pending. Performance is unknown for the new owner.

### Root producer implementation candidate

A job can now bind one exact pending Task publication to its unstarted asynchronous
root. Resolver identity is authenticated against store, thread and full Task handle.
The inline producer retains its result shape and construction-root domain. Pending
producer Tasks are traced independently of frame values. Actual root Return is
required for completion; complete canonical results are copied once into escaping
owned Task storage before settlement. Repeated settlement is rejected. Unsettled
producer cancellation occurs before root retirement or during job destruction.
Await cancellation continues to affect only its waiter, while producer retirement
cancels that producer's output Task.

Backend/automation benefit is detached async result lifetime; agent verification
has explicit pre-Return/repeated-settlement rejection and pending producer roots.
Placement is runtime core. Complexity is one inline producer record per async job
and one escaping result construction per completion. Parent-call preparation,
atomic scheduler admission, producer failure propagation, native services and
complete product selection remain pending. Candidate tests cover String/Void/record
results, GC of a producer without a caller root, cancellation and owned result
survival after job retirement. Review/gates/performance are not yet qualified.

Producer review correction: settlement does not release the producer's Task root.
The bound producer traces its Task until root retirement/reset, covering collection
between settlement and consumer publication. The settled flag controls only
cancellation and duplicate completion. Added a collection at this precise handoff
before any external consumer root. The initial candidate acquisition was cancelled
and retained before source correction; owned process/log retirement was confirmed.

### Parent async admission: commit and failure boundaries

This is the next implementation contract, not an implemented scheduler. A parent
call preparation owns an unpublished child job, its pending Task publication, and
a reserved scheduler slot. The preparation must authenticate the actual pending
instruction and executable target before allocating or copying arguments. Both
jobs must belong to the same checked program, canonical type domain and reference
domain. Closure environments require a separately authenticated capture owner;
a direct-call implementation must reject them until that owner is implemented.

The preparation sequence is: reserve an idle scheduler slot and runnable capacity;
construct the child root; copy and validate all canonical arguments; bind execution,
services and the producer; validate the parent Task destination. No collection,
user callback or child execution may occur during this sequence. These exclusions
are lexical guards, not a permanent global collection prohibition. Every failure
before commit cancels the unpublished Task and releases the reservation, leaving
the parent instruction and destination untouched.

Commit publishes the Task into the parent destination, advances the parent cursor,
and converts the reserved slot into a runnable child. These operations must require
no allocation, callback or fallible queue insertion. A child cannot become visible
to dispatch before its producer root is active. A retained preparation cannot be
committed twice; scheduler identities include a generation to reject stale reuse.
After commit, dropping the caller's Task value does not cancel the producer.

The scheduler owns settlement and retirement. Successful Return seals the escaping
result once. Execution failure rejects the Task with the language error contract;
explicit cancellation cancels it. These states must not be conflated. Failure while
constructing an escaping result must leave a terminal, observable outcome and must
not strand a pending producer. The current root producer's retirement cancellation
is a cleanup mechanism; it does not yet implement this complete failure contract.

Required acceptance covers allocation failure at each preparation boundary,
exhausted scheduler capacity, an invalid Task destination, exact argument transfer,
discarded caller receivers, GC immediately after commit and settlement, nested
spawn, stale reservations and notifications, and session shutdown with runnable
and suspended children. Reference and generated execution must use the same commit
owner. Only after these gates and native host integration pass can ordinary product
selection change and the fixed telemetry application be measured again.

### Root producer correctness checkpoint (2026-10-10)

The corrected acquisition
[validation](../plan/evidence/job-producer-corrected-gates-1791612740455097000/validation.json)
passes twenty-four normal and twenty-four ASan/UBSan executables. Forty-eight pinned
source files and archived copies were authenticated. Producer tests exercise
String, Void and two-word record results, independent pending producer roots,
immediate collection after settlement before consumer handoff, duplicate settlement
rejection, cancellation and result survival after job retirement in reference and
generated execution. Source review accepted the settlement-root correction. The
initial cancelled acquisition is retained. Generated products totaling 414,733,970
bytes were retired after empty open-handle checks; evidence and identities remain.
Sanitizers cover C++ hosts/helpers, not emitted instructions; leak detection was
disabled. Preparation OOM coverage, language failure propagation, parent async
admission, scheduler and native service integration remain pending. This checkpoint
does not select the new owner for ordinary product execution or establish speedup.

### Cross-job argument preparation candidate

The typed transfer kernel now supports distinct job storage owners. Both owners
must share exact canonical layouts and reference authority. The destination must
be unbound and running, and the source must be running. Both job guards and lexical
storage borrows exclude reentry and collection. All selected source words are
staged in destination scratch before initialized flags or visible values change;
duplicate destinations, missing initialization or shape mismatch leave visible
values unchanged. The same kernel still handles synchronous argument and return
transfer, including parallel copies and zero-width values.

This mechanism belongs in the runtime core and enables backend/automation async
invocations without registered frame adapters. Complexity is a second lexical
owner guard and distinct-storage borrow, with no allocation on successful copy.
Tests include allocation-disabled copy, destination-only GC retention, partial
mapping failure, duplicates, shape mismatch, foreign reference authority, frozen
owners and stale destination handles. The first acquisition was cancelled after
review found a missed synchronous return call-site signature update. The corrected
source passed review and fresh exact-source normal/sanitizer gates are running.
Parent call authentication, scheduler reservation/commit and product integration
remain separate unfinished requirements. No performance conclusion is supported.

### Scheduler mechanism comparison (2026-10-10)

The official [Go runtime source](https://go.dev/src/runtime/proc.go), `newproc`
and `newproc1`, separates constructing execution state from placing it on a run
queue. A newly allocated goroutine is registered in a dead state before its stack
is initialized, so the collector cannot interpret incomplete stack contents.
VJ should preserve that ordering invariant: reserved/preparing jobs are not runnable;
their arguments and producer root become valid before queue admission. Go's M/P
worker management and preemption machinery solve parallel scheduling problems
beyond this thread-owned VJ domain and should not be copied into its local admission
path. A bounded reservation is VJ's proposed mechanism for eliminating fallible
queue insertion after parent Task publication; it is not a claim about Go's queue
capacity or allocation behavior.

The official [Rust Waker contract](https://doc.rust-lang.org/std/task/struct.Waker.html)
permits coalescing multiple wakes into one poll. For VJ, readiness is a scheduling
signal, while the Task store remains the authority for terminal state and result.
The proposed job scheduler therefore maintains at most one runnable entry per job,
checks generation and current wait identity, and reads Task state when resuming.
It must reject stale notifications after retirement and must not treat queue event
count as completed-result count. Coalescing needs no duplicate queue allocation,
but adds an explicit queued flag and identity checks. The existing Await token
mechanism remains subject to integration gates rather than establishing scheduler
acceptance on its own.

Implementation sequence: exact parent call preparation and unpublished child;
bounded session slot reservation and nonallocating commit; runnable/waiting owner
transitions; joint-root collection; native service routing; full application
selection and equivalent product measurements. Required evidence includes both
GC visibility during preparation and lossless wake/resume behavior. This comparison
selects invariants, not a performance prediction.

### Cross-job argument preparation checkpoint — 2026-10-10

[Exact-source validation](../plan/evidence/job-cross-transfer-corrected-gates-1791613428547265000/validation.json)
passes 24 normal and 24 ASan/UBSan executables. The shared staged transfer kernel
supports distinct job storage with exact canonical/reference ownership and dual
lexical guards. Tests establish allocation-disabled successful transfer, unchanged
visible destinations on partial/duplicate/type failures, frozen/stale/foreign owner
rejection, zero-width values and destination-only managed-reference GC retention.
The synchronous call/return regression matrix also passes. Source review accepted
the corrected call-site migration; the cancelled predecessor remains retained.
Forty-eight source pins and copies were authenticated; 413,169,055 generated bytes
were retired with binary identities retained. Sanitizers cover C++ hosts/helpers,
not emitted code, and leak detection was disabled. Actual async call preparation,
scheduler commit and native/product integration remain pending. New-owner performance
is unknown; prior telemetry ratios remain CPU 7.2007x, p95 4.2844x and observed
throughput 0.1758x Node. This is correctness acceptance, not product parity.


### Actual async call preparation candidate

`prepare_async_child` authenticates the deepest running caller's actual pending
`CALL_DIRECT` instruction, frozen site, asynchronous nonclosure target, Task store
and construction-root authority. It creates a private independent job, copies
canonical arguments through the staged cross-job kernel, inherits the checked
program, generated code, module and operation owners, and binds the output producer.
No parent destination or cursor is changed. Failures before producer adoption
cancel the pending publication; after adoption the child owns cancellation.

The opaque preparation exposes collection roots and a collection lease, but no
execution or caller-publication API. Its child is therefore not runnable before
scheduler admission. The preparation retains copied inputs and program/service
owners independently of the parent stack. Scheduler integration must validate its
retained caller handle, function, instruction, sequence and frozen site, reserve
capacity, and perform the nonallocating commit before exposing execution. Multiple
uncommitted preparations must never allow duplicate commit of one parent call.

Placement is runtime core; backend/automation benefit is independent language task
lifetime without registered frame adapters. Complexity is one preparation owner
per async admission and one child job, not a wrapper per instruction. Source review
accepted the preparation scope. The new tests enter real async direct-call sites
for record and Void results, inject twenty-four allocation budgets, verify parent
state preservation, reject foreign/frozen root domains, retire the parent frame,
and collect with only child roots before abandoning the preparation. Both reference
and generated execution targets are included in the running twenty-six-test normal
and sanitizer acquisition. These gates are pending. Scheduler commit, complete
failure propagation, captures, native hosts and ordinary product selection remain
unfinished; performance is unknown for this owner.

Async preparation compile correction: the initial exact-source build failed because
the implementation redundantly called the private `ConstructionRoots::idle`.
Public `belongs_to` already checks both idle state and exact reference authority.
The duplicate private call was removed after terminal process/log retirement;
source review confirmed the unchanged guard contract. Failed evidence is retained
and a fresh acquisition is running against new source pins. No test success or
product completion is inferred from this correction.

Async preparation test correction: the normal build succeeded and twenty-four
regression executables passed. Both new preparation tests failed at an assertion
that `advance` would replay an unresolved pending Effect. The cursor contract
explicitly rejects such advance without consuming the pending call. The tests now
assert that rejection; repeated preparation attempts and final successful
preparation still authenticate the same pending call, and the receiver remains
uninitialized. Review accepted this correction. The failed acquisition and raw
logs remain retained, and fresh source-pinned gates were launched after terminal
process/log retirement. This is a test contract repair, not a runtime behavior
change or a passing acceptance claim.

### Wake routing boundary for the job scheduler

The current ready queue retains one-shot token links, and Task waiters retain weak
tokens. A token identifies its own queue/lifecycle, but carries no job identity.
A job scheduler must not search every suspended job for a matching token on each
wake, nor allocate a token-to-job hash entry per Await. That would introduce a
second mutable ownership table and workload-dependent wake cost.

The selected integration design adds immutable scheduler routing identity to a
token when it is constructed: scheduler domain, slot index and slot generation.
An Await attempt additionally retains its exact token in the job/slot. The queue
continues to deliver the token; the scheduler authenticates domain, slot generation,
waiting state and exact retained token before resuming. Repeated suspension in one
slot cannot accept a previous attempt's token, even when the slot generation has
not changed. Slot retirement increments generation; exhausted generations retire
that slot rather than allowing an ABA identity. Routing contains no owning job
pointer and does not extend a retired job's lifetime.

The scheduler's slot table and runnable ring are allocated at session construction.
One active job has at most one runnable entry. Admission reserves a slot before
child preparation, and parent publication cannot allocate or fail to enqueue.
Task result ownership remains in the Task store; slot ownership controls execution
and producer roots. Joint collection freezes slots/jobs, module state and construction
roots before walking them. This proposal requires changes at ready-token creation,
job Await issuance and scheduler routing, with stale/foreign/repeated-wake tests.
It is not implemented or accepted by the current preparation acquisition.

### Async call preparation checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-async-preparation-final-gates-1791614447955555000/validation.json)
passes 26 normal and 26 ASan/UBSan executables. Actual pending direct async calls
prepare independent child jobs, copy canonical parameters, inherit program/service
owners and bind producer Tasks while leaving parent destinations/cursors untouched.
The opaque preparation is not runnable and owns cancellation when abandoned. Tests
cover record/Void calls, twenty-four allocation budgets, unchanged parent state,
foreign/frozen root rejection and child-only GC after parent frame retirement in
reference and generated execution. Source review accepted both corrections. Initial
private-access build failure and incorrect pending-Effect test expectation are
retained as failed evidence. Forty-nine source pins and copies were authenticated;
451,607,270 generated bytes were retired with identities preserved. Sanitizers cover
C++ hosts/helpers, not emitted instructions; leak detection was disabled.

Scheduler capacity reservation, atomic caller publication/queue admission, execution
failure propagation, capture/native hosts and ordinary product selection remain
pending. New-owner performance is unknown. Last measured telemetry product ratios
remain CPU 7.2007x, p95 4.2844x and observed throughput 0.1758x Node; this correctness
checkpoint does not establish product performance progress or completion.


### Bounded scheduler admission candidate

`ComponentJobScheduler` owns a fixed slot table, free-index stack and runnable ring
allocated at construction. Slots transition Free -> Reserved -> Ready -> Running
-> Free, with generation exhaustion retiring the slot. Reservations retain the
state domain and roll back unpublished preparation on abandonment; scheduler
shutdown cancels owned children and invalidates retained reservations safely.
Scheduler identity, slot generation and state authenticate every dispatched ID.

Preparation checks the parent execution thread before reading mutable program,
reference or Task owners. Commit validates the exact retained parent frame, function,
instruction, sequence, frozen site, pending producer and Task receiver before
publication. Both job guards and the scheduler guard exclude reentry/collection.
The reserved slot guarantees queue capacity. Task publication, parent cursor/sequence
advance, child ownership transfer and runnable insertion perform no allocation or
callback. Duplicate preparations cannot commit the same call after its cursor
advances. A queued child cannot execute until pop changes its state to Running.
Actual child Return is required for successful producer settlement and retirement.
Explicit cancellation releases execution roots and cancels an unsettled output Task.

A scheduler collection lease freezes both prepared and admitted jobs. Root traversal
requires the lease and rejects null context, reentry and the wrong thread. Session
module/global/native roots must still be composed explicitly. Current dispatch
supports advancing a root and settling its Return; Await wake routing, nested-call
orchestration, execution-error rejection, native hosts and ordinary product
selection are not yet integrated.

Runtime-core benefit is deterministic async admission with no registered-frame
adapter or per-wake ownership map. Complexity is bounded slot metadata, one opaque
reservation and one runnable identity per admitted job. Tests exercise full capacity,
foreign reservation/parent threads, prepared roots before commit, allocation-disabled
commit, duplicate commit/preparation, frozen mutation rejection, parent retirement,
child result lifetime, stale IDs, cancellation and reservations outliving shutdown
in reference/generated execution. Source review accepted the corrected thread-first
check and null-context guard. The 26-target normal/ASan/UBSan acquisition is running;
no passing checkpoint or product performance claim is made yet.

### Await routing and failure settlement integration steps

Ready tokens will carry a small immutable routing key independent of scheduler
header types, avoiding a header ownership cycle. The key contains scheduler domain,
slot and generation; the slot also retains the exact current Await token. Await
issuance creates this keyed token and binds it to the actual pending suspension.
A taken notification can change Waiting -> Ready only after key, generation, phase
and token identity checks. Repeated wakes cannot create duplicate runnable entries.
Resume reads the authoritative Task state and publishes its result before releasing
the wait token. A foreign or stale token cannot settle, cancel or resume a job.

Execution failure must settle the producer as Rejected; cancellation remains a
separate terminal state. The present Task rejection API copies a string-view
message before publication, which can allocate. The next failure boundary should
accept an already owned diagnostic by move and provide a distinct fixed
out-of-memory failure representation that does not allocate during settlement.
Ordinary diagnostic reads can materialize text later. Notification remains a
nonallocating state transition; a failure to allocate diagnostic/result storage
must not strand the producer Pending or silently convert rejection to cancellation.
This proposed representation must be checked against the language error contract
before changing the Task store and scheduler. It is not implemented by admission.

Required integration gates include immediate fulfillment before parking, pending
fulfillment after parking, rejection, explicit cancellation, allocation failure
while escaping a result, stale tokens at a reused Suspend site, retired-slot wakes,
foreign scheduler keys, GC while Waiting/Ready/Running, and shutdown with queued
and suspended work. Both reference and generated execution use one routing and
failure owner. Admission's current tests do not prove any of these new cases.

### Scheduler admission correctness checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-scheduler-admission-gates-1791615342894655000/validation.json)
passes 26 normal and 26 ASan/UBSan executables. Bounded slot reservation precedes
child preparation; commit publishes the Task, advances the parent and queues the
child without allocation. Tests exercise duplicate commit/preparation, full capacity,
foreign reservation/parent threads, frozen mutation rejection, prepared/admitted
roots, parent retirement, actual child Return, result lifetime, stale identities,
explicit cancellation and reservation lifetime beyond scheduler shutdown in
reference and generated execution. Source review accepted the thread-first and
null-context corrections. Fifty source pins/copies were authenticated and
440,049,663 generated bytes retired with identities/evidence retained. Sanitizers
cover C++ hosts/helpers, not emitted instructions; leak detection was disabled.

Await routing, nested-call orchestration, execution-error rejection, native hosts
and ordinary product selection remain incomplete. The new owner's performance is
unknown. Previous telemetry product ratios remain CPU 7.2007x, p95 4.2844x and
observed throughput 0.1758x Node; this checkpoint does not establish product parity.


### Explicit failure settlement candidate

The Task store now distinguishes Execution and OutOfMemory failure kinds while
retaining Rejected as the terminal Task state. An owned execution diagnostic is
accepted by value and moved into the shared settlement kernel; aliasing the input
message with the error-output variable cannot erase it before transfer. Successful
publication and waiter notification require no diagnostic allocation. Existing
string-view rejection still prepares a copy before publishing the terminal state;
a failed copy leaves the Task Pending with no failure kind installed.

OutOfMemory settlement records a fixed kind without building diagnostic text.
Diagnostic reads materialize text later and may allocate. The official
[HotSpot source](https://github.com/openjdk/jdk/blob/master/src/hotspot/share/memory/universe.cpp),
`gen_out_of_memory_error` and `should_fill_in_stack_trace`, uses preallocated/default
OOM errors and avoids recursive backtrace allocation for its fallback. VJ borrows
the invariant that reporting memory exhaustion must not require fresh diagnostic
storage; it uses a Task-entry discriminant rather than Java exception objects or
a preallocated backtrace pool. The tradeoff is reduced OOM diagnostic detail.

Job rejection requires an actual failed execution frame and exact unsettled root
producer. After settlement it cancels retained waits and marks frames failed;
scheduler rejection then releases the execution slot. Cancellation remains a
separate operation/state. These are explicit ownership-boundary APIs, not automatic
Runtime routing. Calling a rejection API before actual execution failure is invalid.
Session dispatch still needs to route failures and exceptions through these APIs
before retiring jobs; this candidate alone cannot prove that no product Task is
stranded on every failure path.

Runtime-core placement benefits backend/automation error observability and agent
repair by preserving failure kind and owned diagnostics. Complexity is one small
Task discriminant and two explicit settlement forms sharing one publication path.
Tests disable allocation during owned/OOM rejection and notification, verify
string-view copy failure atomicity and input/output aliasing, propagate failed
Await diagnostics, and force result-escape OOM before producer/scheduler rejection
in reference/generated execution. Source review accepted the explicit boundary;
the 27-target normal/ASan/UBSan acquisition is running. Automatic routing, Await
scheduler integration, native hosts and product performance remain unqualified.

### Explicit failure settlement checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-failure-settlement-gates-1791616308456273000/validation.json)
passes 27 normal and 27 ASan/UBSan executables. Task rejection accepts moved owned
diagnostics, and OutOfMemory failure is represented without allocating diagnostic
text during settlement. Job rejection requires an actual failed execution and exact
unsettled producer; scheduler rejection releases its execution slot afterward.
Tests cover allocation-disabled settlement/notification, diagnostic copy failure
atomicity, input/output aliasing, Await failure propagation and escaping-result OOM
in reference/generated execution. Source review accepted this explicit boundary.
Fifty-one source pins/copies were authenticated; 445,481,835 generated bytes were
retired with evidence and identities retained. Sanitizers cover C++ hosts/helpers,
not emitted instructions; leak detection was disabled.

Automatic dispatch failure routing, Await scheduling, nested calls, native hosts
and ordinary product selection remain pending. New-owner performance is unknown.
Previous telemetry product ratios remain CPU 7.2007x, p95 4.2844x and observed
throughput 0.1758x Node; correctness acceptance does not establish product parity.


### Automatic scheduler failure routing candidate

Scheduler advance now returns either a normal execution boundary or an explicit
rejected-task outcome. Invalid identities, zero quantum and unresolved caller
protocol errors remain API errors and do not mutate Task state. Only an actual
failed execution frame enables rejection. Normal diagnostics move into the Task;
`bad_alloc` settles OutOfMemory without allocating diagnostic text. Standard C++
exception text is copied into owned storage; failure to copy that escaping text
settles OutOfMemory. Unknown exceptions use a generic execution diagnostic, with
the same diagnostic-allocation failure rule.

Producer finish returns either successful settlement or the failure kind. Result
construction OOM is routed automatically before slot retirement. The two explicit
scheduler rejection methods were removed so callers cannot accidentally choose
cleanup cancellation instead of this dispatch boundary. Job rejection primitives
remain the underlying owner mechanism. Rejection releases the slot only after Task
settlement, notifying observers while producer roots still exist. Await, nested-call
orchestration and native-effect completion still require integration with this owner.
This candidate does not establish automatic routing for the ordinary product.

Runtime-core benefit is one failure and retirement owner for backend tasks and
agent-visible rejection kinds. Complexity is an explicit advance outcome and
central exception routing. Fixtures inject actual function-authority rejection,
`bad_alloc`, standard and unknown exceptions into a used function reference before
its direct call, and diagnostic-copy OOM using an already constructed long exception.
Tests also exercise automatic escaping-result OOM, notification, stale identities,
GC and invalid-quantum nonmutation in reference/generated execution. Source review
accepted the routing and gates; a missing-field initialization warning was avoided
with an explicit empty optional initializer. The 27-target normal/ASan/UBSan
acquisition is running. Product integration and performance remain unknown.

### Automatic failure routing checkpoint — 2026-10-10

[Exact-source acquisition](../plan/evidence/job-automatic-failure-gates-1791617625988745000/validation.json)
passes 27 normal and 27 ASan/UBSan executables. Scheduler advance distinguishes
normal boundaries from rejected-task outcomes; only actual failed execution frames
trigger rejection. Finish automatically routes result-escape failure before slot
retirement. Invalid IDs and zero quantum leave Task state unchanged. Tests inject
authority rejection, bad_alloc, standard/unknown exceptions and diagnostic-copy
OOM through actual used function references, and verify automatic result OOM,
observer notification, stale IDs and GC in reference/generated execution. The
redundant manual scheduler rejection entrypoints were removed. Source review
accepted the routing and expanded gates. Fifty-one source pins/copies were
authenticated; 446,038,363 generated bytes retired with evidence/identities retained.
Sanitizers cover C++ hosts/helpers, not emitted instructions; leak detection was
disabled.

Await wake/resume routing, nested-call orchestration, native-effect integration
and ordinary product selection remain pending. These gates do not establish
complete product failure handling. New-owner performance is unknown; last measured
telemetry ratios remain CPU 7.2007x, p95 4.2844x and observed throughput 0.1758x Node.


### Await routing metadata candidate — 2026-10-10

Ready tokens now capture an immutable domain, slot and generation route at
construction. Job Await issuance forwards that route without retaining a scheduler
or job pointer. The existing Await fixture asserts exact metadata preservation.
C++ review accepted ownership and compatibility; a syntax check passed with the
existing literal-pool indentation warning. The 27-target normal and ASan/UBSan
regression acquisition is running in `job-await-route-gates-1791618589822046000`.
Scheduler parking, notification authentication and resumption remain unimplemented.
This precursor is not correctness acceptance or product performance evidence.

### Scheduler Await dispatch refinement — proposal, 2026-10-10

Scheduler advance should issue the wait when actual execution yields Await,
rather than require the product driver to pair two separate public operations.
The successful transition publishes the retained token and Waiting phase together.
A notification may already be queued when an input Task was fulfilled before
issuance; the execution thread cannot pump that queue until the transition finishes.
The scheduler pump authenticates domain, slot, generation, Waiting phase and exact
token identity before appending one runnable entry and changing the phase to Ready.
Pop changes Ready to Running; the next advance completes the retained wait before
executing another instruction. A failed completion uses the existing automatic
producer rejection boundary. Invalid external IDs remain API errors.

This adopts the separation between notification and execution described by the
[Rust Waker contract](https://doc.rust-lang.org/std/task/struct.Waker.html): wake
requests execution and repeated wakes can coalesce. VJ does not adopt cross-thread
Waker invocation for this queue: native completion transport must deliver on the
execution thread before mutating Task state. This avoids new atomic ownership in
job storage; it requires the existing native inbox boundary to preserve wakeup.

Cancellation must release Waiting tokens before destroying job storage; cancelling
an input waiter must not cancel its independent producer. Initially Ready jobs
remain owned by their runnable entry until pop or scheduler shutdown, so cancellation
cannot create stale ring entries that consume the reserved capacity. If public
queued cancellation is required by product integration, replace the ring ownership
contract explicitly rather than append stale entries and hope subsequent pops drain
capacity. Shutdown releases both queued and Waiting slots without user callbacks.

A token-allocation failure after authenticating an actual Await is an execution
failure, not an invalid API request. The owning job boundary must mark the frame
Failed before throwing so automatic OOM settlement can run without allocating a
message. Publication remains absent on failure. Required tests cover both immediate
and delayed fulfillment, repeated suspension, input failure and OOM, cancellation
before notification pumping, slot reuse, frozen roots and shutdown. These decisions
remain proposals pending implementation and reference/generated execution gates.

### Scheduler Await fixture prepared — candidate, 2026-10-10

`component_job_scheduler_await_test.cpp` defines actual typed direct async calls
whose children Await externally produced String, Void or record Tasks. Cases include
immediate/delayed input settlement, normal rejection and cancellation, notification
pumping without allocation, result resume without allocation, diagnostic OOM,
wait issuance OOM, repeated suspension, cancellation before pump, cancelled-slot
reuse, parent retirement, GC while Waiting/Ready and shutdown with queued or
suspended work. It is not registered or passing yet: scheduler integration is
pending while the preceding exact-source acquisition remains live.

Source review found no blocking fixture ownership/signature defect. The optional
immediate-input plus issuance-OOM branch was corrected to avoid settling twice and
is now included. Slot reuse tests late cancelled-token removal and stale job IDs;
it does not inject arbitrary foreign/stale tokens into the scheduler's private
notification queue. Routing authentication still requires implementation review;
this fixture alone must not be described as complete adversarial token coverage.

### Scheduler Await integration implemented candidate — 2026-10-10

The proposed automatic Await boundary is implemented: scheduler-owned notification
queue and retained slot token, Waiting phase, authenticated notification pump and
completion before resumed execution. Actual wait issuance exceptions mark execution
Failed for automatic OOM/rejection routing. Running/Waiting cancellation and shutdown
remove retained waits before execution storage can disappear. Ready cancellation is
not exposed: its runnable entry owns the slot until pop or shutdown.

The 29-target normal/generated and ASan/UBSan acquisition is running in
`job-scheduler-await-gates-1791619249006160000`. It executes both new Await fixtures before
building/running the broader regression matrix. The preceding route acquisition
passed 27+27 gates with 51 authenticated pins; generated storage is explicitly leased
to this successor for incremental builds, with previous binary identities retained.
No scheduler Await or product performance acceptance is claimed before these gates.

### Remaining dispatcher boundary — design investigation, 2026-10-10

Scheduler Await integration currently drives the admitted root only. Product
replacement still requires direct synchronous and asynchronous calls at arbitrary
job depth, indirect/captured calls, module/allocation effects and native hosts.
Existing job execution gates manually enter/finish synchronous calls; they establish
frame behavior, not scheduler orchestration. This gap must be closed before selecting
the owner for ordinary `vj run` or measuring it against the current product.

The active cursor should be derived from the job's deepest Record memory/slot,
not stored in another continuation owner. A scheduler dispatch quantum must cover
instructions across all synchronous children: ManagedCall enters the exact frozen
site; a non-root Return stages the result into its caller and retires that child;
only root Return reaches producer completion. Aggregate consumed steps must never
reset to a full quantum at each call/return. Child allocation/capacity failure at an
authenticated actual call is execution failure and must reject the producer while
preserving failed-job roots through settlement. Invalid external APIs retain their
existing nonmutating behavior. Internal admission cannot recursively call public
scheduler methods while the scheduler Busy guard is held; reserve/prepare/commit
need one owning admission kernel with the same atomic-publication contract.

An Await in a synchronous child must retain its exact child cursor until resume;
the scheduler Slot's root remains producer authority, not the resume handle.
Thus root-only Await acceptance must not be extrapolated to nested suspension.
Required next gates include nested direct calls, deep recursion/capacity failure,
quantum exhaustion around call/return, child-only managed roots, child failure
propagation, async admission from an admitted job and suspension at nested depth.
These are requirements for the remaining implementation, not accepted coverage.

### Nested synchronous scheduler dispatch candidate — 2026-10-10

Scheduler advance now derives the active handle from the deepest job Record.
ManagedCall enters its frozen direct site, non-root Return completes the inline
call edge and retires that frame, and only root Return escapes to producer finish.
The remaining quantum is shared across children and aggregate steps are reported;
a call or return that consumes the final step yields with the newly active cursor.
Call allocation/capacity failure marks actual execution Failed before automatic
producer settlement. Await/resume uses the deepest cursor; nested suspension remains
unaccepted until a valid language fixture establishes it.

New reference/generated fixtures cover record/Void results, 1/3/24 synchronous
helpers, quantum1/128, collection between yields, capacity exhaustion, segment
allocation OOM and leaf function-authority/exception failures. The initial unregistered
fixture naming collision is retained and was repaired before source pinning.
The 31-target normal and ASan/UBSan acquisition is running in
`job-scheduler-call-gates-1791619654785726000`. Prior Await gates passed 29+29,
52 pins/copies were authenticated and product storage is explicitly leased to this
successor with earlier binary identities retained. Product selection, indirect/captured
calls, internal async admission and native host effects remain pending; no new-owner
performance acceptance follows from this implementation candidate.

### Nested fixture SSA correction — candidate, 2026-10-10

Full CFG admission rejected undefined SSA slots in the initial nested-call fixture.
Source review independently identified the same declaration defect: terminal bodies
without fault instructions define one value; nonterminal Void calls define two;
other bodies define three. The fixture now declares these exact populations.
The failed acquisition and source snapshots are retained; the corrected 31-target
acquisition is running in `job-scheduler-call-corrected-gates-1791619789335855000`.
Runtime review found no blocking ownership or cumulative-quantum defect. Correctness
acceptance still requires executed reference/generated and sanitizer gates.

### Nested-call GC fixture correction and normal gates — 2026-10-10

The SSA-corrected fixture reached GC and correctly failed because its default heap
had no immutable direct-code authority for live FunctionId roots between quantum1
steps. The fixture now supplies ComponentCodePolicy pinned to its admitted immutable
program, authenticating tag/index independently of shape/signature validation and
fault injection. The predecessor remains retained with disposition. Both new
reference/generated tests and the full 31-target normal matrix now pass in
`job-scheduler-call-root-gates-1791619899958525000`; ASan/UBSan is still running.

Quantum-bounded execution alone does not establish scheduler fairness. The current
API returns Yield while retaining Running ownership; ordinary product integration
must define how that job returns to the existing runnable ring without a second
external continuation/queue owner. A reschedule transition or automatic Yield
admission must authenticate the actual yielded cursor and preserve one entry per
slot, including cancellation and quantum1 gates. This remains an explicit remaining
scheduler contract, not accepted round-robin behavior or product parity.

### Nested scheduler correctness checkpoint — 2026-10-10

`job-scheduler-call-root-gates-1791619899958525000` passes all 31 normal and
31 ASan/UBSan executables. Runtime and corrected fixture reviews accepted direct
nested call/return ownership, cumulative quantum, code-root tracing and failure
propagation. Fifty-three source pins/copies were authenticated. After terminal
process/handle verification the reused-build lease chain was closed and 537,599,898
generated bytes retired, preserving all successful/failed acquisitions and each
recorded generation's binary identities. Sanitizers cover C++ hosts/helpers, not
emitted instructions; leak detection was disabled.

Accepted scope includes record/Void results, 1/3/24 helper frames, quantum1/128,
GC between steps, capacity/segment OOM and leaf authority/exception failures.
It does not prove fair runnable rescheduling, arbitrary nested suspension, internal
async admission, indirect/captured calls or native/product integration. The new
owner remains outside ordinary product selection and its performance is unknown.

### Runnable ownership redesign — selected proposal, 2026-10-10

The current ring cannot remove an arbitrary Ready job without a scan or retaining
stale entries. Automatic quantum rescheduling requires a single runnable owner and
bounded occupancy even when jobs are cancelled before pop. Replace the ring with
intrusive previous/next slot indices and a queued flag inside the already preallocated
slot table. State holds head/tail/count; enqueue, pop and removal are constant-time
and nonallocating. The extra cost is two indices and a flag per execution slot; no
second heap allocation, token map or external continuation queue is introduced.

Go's runtime gQueue embeds scheduling links in goroutines rather than allocating
queue nodes ([official source](https://go.dev/src/runtime/proc.go)). VJ adopts embedded
queue membership but uses indices into its fixed slot table and a doubly linked
queue to support authenticated arbitrary Ready cancellation. This is a thread-owned
FIFO contract, not Go's work-stealing or a cross-thread scheduler implementation.

Every Ready slot is queued exactly once; non-Ready slots are not queued. Release
unlinks before changing generation or destroying job storage. Yield automatically
moves Running to Ready at the tail, including synthetic Yield after a call/return
consumes the final step. The driver must pop again before further advancement.
Notification admission and async commit use the same enqueue kernel. Cancellation
accepts Ready/Running/Waiting and never cancels an independently awaited producer.
Shutdown removes all queue links through the same release kernel.

Required gates cover alternating quantum1 jobs with distinguishable results,
head/middle/tail and single-entry cancellation, capacity reuse and stale generations,
allocation-disabled enqueue/pop/remove, cancellation after notification admission,
GC of requeued jobs and shutdown with queued work. Claims are confined to FIFO
rotation for fixed quanta; instruction counts are not wall-clock latency guarantees,
and long native host operations still require the separate host contract.

### Intrusive runnable owner candidate — 2026-10-10

The selected FIFO design is implemented: previous/next indices and queued flag
inside fixed execution slots; one enqueue/unlink kernel; automatic real/synthetic
Yield admission to the tail; Ready/Running/Waiting cancellation; release unlinks
before generation/owner retirement; shutdown validates an empty queue. Nested-call
fixtures now pop after Yield and Await fixtures cover cancellation after pumping.
New reference/generated queue fixtures exercise three distinguishable jobs with
quantum1 rotation, head/middle/tail and single-entry cancellation, reused capacity,
stale IDs, successful queue mutations with allocation disabled and shutdown.
C++ source review accepted this scope. The 33-target acquisition is running in
`job-scheduler-queue-gates-1791620460293682000`, with six affected scheduler gates
executed before the full normal/sanitizer matrix. No acceptance or product speedup
is claimed until the relevant gates and ordinary workload integration complete.

### Internal async admission boundary — next implementation design

An admitted job must spawn managed async callees through the same reservation,
preparation and commit kernel as external admission. Calling public scheduler methods
from advance would violate its Busy guard; removing the guard or adding a second
publication path would weaken ownership. Extract private reserve-slot, prepare-slot
and commit-slot operations whose caller holds the execution-thread/Busy authority.
Public Reservation APIs validate their external lease and delegate to these operations.
The dispatcher uses a private scoped slot rollback guard; external Reservation
destruction keeps its existing prohibition against reentrant mutation.

At an authenticated Effect for a direct async call, reserve a slot before preparing
an independent job/producer; commit publishes the caller Task destination, advances
its exact pending cursor and enqueues the child without allocation. Rollback cancels
unpublished children before any failure reaches the parent producer. Capacity or
preparation failure at actual execution marks the active parent frame Failed and
settles its producer; invalid external preparation APIs remain nonmutating. The
existing instruction quantum is consumed by the actual call and must not reset.

Required gates use an async root that spawns and Awaits another async function,
with record/Void results, parent/child-only roots, capacity exhaustion, preparation
allocation budgets, child rejection and OOM, notification admission and teardown.
A successful child does not authorize cancelling its independently created input
producer. Native host Effects and captured indirect calls remain separate contracts;
this design is not an alternate prepared performance lane or product acceptance.

### Internal spawn fixture prepared — candidate, 2026-10-10

`component_job_scheduler_spawn_test.cpp` defines actual async parent functions which
spawn and Await independent record/Void children. External admission selects the
parent; tests use quantum1/32, execution capacity1, thirty-two preparation/issuance
allocation budgets, child authority/bad_alloc/standard/unknown failures, joint GC
with the observed output rooted, independent-child draining after parent failure
and complete slot-capacity recovery. Immutable code-root policy remains distinct
from signature validation and child-only fault injection. Syntax and source review
passed; the fixture is not registered or executed yet because internal admission
has not been implemented and the preceding queue acquisition still owns pinned code.

The current failure contract classifies child allocation failure as child OOM;
consuming that rejected Task is a parent Execution failure unless parent diagnostic
materialization itself runs out of memory. These tests must not relabel the awaiting
parent as its child's allocation site. Allocation-budget cases may complete or
produce a settled OOM rejection, but must never leave the observed Task Pending or
strand child slots. This is correctness coverage under construction, not performance
acceptance for an alternate execution path.

### Shared internal/external async admission candidate — 2026-10-10

The reservation/preparation/commit kernel extraction is implemented without removing
public reentrancy checks or adding another publication path. A private scoped rollback
operates only under the dispatcher's Busy ownership. An authenticated direct async
Effect reserves capacity, prepares an independent producer/job, commits Task destination,
parent cursor and child FIFO membership, then continues the existing quantum. Failed
preparation rolls back before parent rejection; exceptions mark actual parent execution
Failed for automatic OOM settlement. The 35-target acquisition is running in
`job-scheduler-spawn-gates-1791621302280369000`. New source-shaped record/Void parent/
child gates include quantum1/32, capacity failure, thirty-two allocation budgets,
child failures, joint roots, independent-child completion and capacity recovery.

Prior FIFO gates passed 33+33 with 54 authenticated source pins/copies and source
review approval. Product storage is explicitly leased to this successor for incremental
builds; earlier binary identities remain preserved. No internal-spawn, full product
or new-owner performance acceptance is claimed before the relevant executed gates.

### Internal async admission correctness checkpoint — 2026-10-10

`job-scheduler-spawn-gates-1791621302280369000` passes all 35 normal and 35 ASan/UBSan
executables. Shared kernel ownership, scoped rollback, Task/cursor/FIFO atomicity,
independent-child lifetime and unchanged instruction quantum passed source review.
The reviewed real record/Void parent/child fixture covers quantum1/32, capacity1,
thirty-two allocation budgets, child authority/exception failures, rooted joint GC,
independent-child draining and full capacity recovery. Fifty-five pins/copies were
authenticated, then 601,015,255 generated bytes retired after the bounded reused-build
lease ended, with evidence and generation-specific binary identities retained.

The inspected existing native invocation code constructs registered frames and
activations and escapes returned values through ValueConstruction. Its binding,
capture-proof and result-lifetime contracts are behavioral evidence; replacement
native event admission must create a real job root without a synthetic source caller
or permanent old-frame adapter. Indirect/captured calls, native event entry/results
and host Effects remain remaining integration contracts. Ordinary product selection
and new-owner performance are unknown. Sanitizers cover C++ hosts/helpers rather
than emitted instructions; leak detection was disabled. No product parity follows
from this correctness checkpoint.

### Effect completion boundary — implementation checkpoint, 2026-10-10

`ComponentJobFrames::complete_effect` now exposes the missing owner-neutral
completion boundary. It authenticates the deepest pending Effect, creates one
lexical `ComponentValueAccess` borrow over the job-owned segment, and advances
the cursor only after the callback succeeds. The callback cannot retain the
borrow, re-enter the job, collect, schedule, or invoke source code. A failed
callback faults the owning record; an exception does the same before it is
propagated. This boundary is the seam required to move host completion out of
`ComponentActivation` without manufacturing a legacy activation.

The job operation path also now passes the admitted aggregate execution
contract explicitly through `execute_kernel`; the previous four-argument call
was stale after aggregate admission gained its capability key. All nine current
job and scheduler regression executables pass in a fresh CMake build, including
execution, allocation, asynchronous calls, await, scheduler call/spawn/queue,
GC, frame ownership and call ownership. This is a correctness and integration
checkpoint only. The ordinary HTTP product still selects
`ComponentExecutionSession`, so no Node-relative performance improvement is
claimed until the host-effect bridge and product owner migration are complete.

### Owner-neutral host effect seam — implementation checkpoint, 2026-10-10

`ComponentHostExecutor::complete_job_effect` now consumes an authenticated
source instruction, its immutable checked function body and a
`ComponentValueAccess` borrow. It validates the exact program, frame layout,
reference owner and host binding before dispatching synchronous stdout or String
contracts. Result publication is supplied by the job owner; no
`ComponentActivation`, `ValueConstruction` result wrapper or legacy frame is
created. Unsupported asynchronous services fail explicitly at this seam until
their scheduler publication contracts are added.

Synchronous clock reads now use the same publication callback; environment
reads and mutations use a temporary rooted `ValueConstruction` only as a host
service transaction and publish its words back into the job borrow. `Clock.sleep`
remains rejected until its timer notification is owned by the scheduler. JSON
parse/stringify/validation now use the same path; parsing temporarily roots the
decoded graph inside the host transaction before publishing it into the job
segment. Filesystem async calls now submit directly to the admitted Task store
and publish the task handle into the job segment; completion remains owned by
the scheduler notification path. Database calls use the same rooted host
transaction and publish their admitted Task/result words without activation.

The host executor regression now drives a real `ComponentJobFrames` instance
through a String host call and completes that call through the new method. The
ordinary product is still unchanged and no throughput or latency improvement is
claimed. The next integration step is to move the remaining clock, environment,
JSON, filesystem and database contracts onto the same owner-neutral interface,
then select the job scheduler from `ComponentProductSession` behind the existing
semantic and response gates.

## Scheduler-owned asynchronous roots — implementation checkpoint, 2026-10-10

`ComponentJobScheduler::submit_root` now admits an external asynchronous root directly into the job-owned execution domain. It validates the frozen function target, creates the pending `Task`, allocates one `ComponentJobFrames` owner, publishes formal arguments into that frame, binds the producer, and queues the job. The returned `RootSubmission` contains only the scheduler identity and the canonical `Task` handle; it does not expose a `ComponentActivation`, callback event, or execution-session frame.

The queue test executes this root through return and settles the Task result. Existing child-call, await, spawn, collection, and execution tests remain green. This is an internal admission seam. The ordinary HTTP product path still uses `ComponentHttpService` and has not been switched to this seam, so no product throughput or latency improvement is claimed.

## Callable root admission — implementation checkpoint, 2026-10-10

`ComponentJobScheduler::submit_callable` now accepts an admitted function value and signature. Direct function values are checked against the frozen function catalogue. Closure values are checked against the exact frozen closure signature, then their capture plan is installed into the new job frame through the bound `ComponentEnvironmentStore`. The job retains the same producer Task and queue ownership rules as a direct root.

The scheduler constructor accepts an exact environment store/root domain when closure roots are required. Existing scheduler users remain direct-domain compatible through the empty optional owner pair. The queue regression covers the direct callable form; closure execution still requires a product-level handler fixture before HTTP migration is claimed.

## Joint collection boundary — implementation checkpoint, 2026-10-10

`ComponentExecutionSession` now accepts an exact-domain `ComponentJobScheduler` attachment for collection. When attached, its existing collection pass freezes scheduler jobs and chains scheduler roots into the same heap/Task/environment traversal before sweeping. Attachment is rejected for foreign program/reference domains and can be detached only by the owning session. This establishes the GC ownership contract required by the future HTTP migration; it does not attach the production HTTP service yet.
