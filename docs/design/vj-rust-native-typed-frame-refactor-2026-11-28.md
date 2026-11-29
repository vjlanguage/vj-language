# Rust Native Typed-Frame Refactor

Date: 2026-11-28
Status: implementation in progress for the open V3-05 root-cause work; not
performance-qualified.

## Finding

The current Rust Cranelift backend generates machine code from checked CFG, but
its internal aggregate representation remains handle-oriented. `NativeActivation`
stores continuation slots as `VjValue`; nominal structs are placed in
`NativeValueStore`; generated field and aggregate operations call back into Rust
to resolve those handles and repeat type, owner, and shape work. R167 and R173
show that the cost is distributed across task-step and aggregate/string
operations. R178 rejected duplicate slot/generation validation as a useful
standalone cause. No single helper has been shown to explain the full measured
CPU gap.

The C++ component path provides the structural reference for this refactor:
checked layouts assign typed word ranges to values, and
`ComponentNativeFrame` owns flat words, initialization state, and explicit
reference publication. Port those ownership and value-operation semantics at
the Rust backend boundary; keep Rust ABI and runtime-specific details where
they differ.

The R185 ARM64 profile also establishes a separate scheduler mismatch. In the
Rust native path, `native_create_task` starts an async child before returning to
the generated caller, recursively entering `advance_native_task_with_owner`.
The C++ path publishes the child Task and appends its typed frame to the active
`ComponentJobFrames`; the job driver advances the deepest frame and resumes
the caller iteratively. The Rust call protocol must become an explicit checked
continuation boundary with exact live-value spills, a child-activation event,
and ordered parent resumption. It must preserve eager async semantics: run the
child through its first suspension or settlement before allowing the parent
past the async call. A plain deferred-task queue would change observable order.

## Refactor direction

Replace the Rust native backend's per-aggregate handle path with a typed frame
representation derived from the checked CFG and its resolved type layouts. Do
not add another execution tier, backend selector, or permanent adapter. Keep
the interpreter and language semantics unchanged.

- Keep scalar values in Cranelift SSA where profitable.
- Give checked nominal value records a compile-time field layout and contiguous
  frame words. Lower field reads and value copies against those ranges instead
  of allocating a `NativeStruct` handle and calling `native_struct_field`.
- Keep identity-bearing mutable arrays, cells, closures, tasks, and strings in
  their owner-managed storage. A record field stores the checked ABI word shape
  for that value, including distinct reference roots and tagged task/callable
  representations; it does not inline mutable identity or duplicate ownership.
- Use one checked layout description for direct native operations, call/return
  boundaries, continuation spills, and GC root walking. A suspended task owns
  its frame storage; generated code never parks a pointer into a task record.
- Materialize and validate the existing host-facing value form only at actual
  host/runtime boundaries. Do not round-trip through it between operations
  that remain inside the checked native frame.
- Preserve exact owner and generation validation, value-copy semantics,
  generic type identity, initialization checks, failure propagation, GC roots,
  cancellation, and suspension/resume behavior. If a type shape cannot be
  represented without ambiguity, reject it before user-visible effects.

This replaces the representation and operation boundary; it is not a cache,
helper bypass, same-block scalarization, or second selector alongside the
current representation. The old owner path is retired only after the new path
passes its isolated correctness and resource-lifecycle modules.

## Shared continuation representation decision

The full VJBlog route run exposed a root mismatch in the partially migrated
continuation path: Cranelift lowering selected an inline `RuntimeConfig` using
callable-target and frame-return facts, while spill-layout construction
recomputed the selector without those facts. The same local consequently had
an inline frame address at lowering time but a single heap-handle spill slot
at suspension. The pointer was later interpreted as a managed handle.

The compiler now freezes a `NativeFunctionFramePlan` per reachable declaration
after callable, parameter, return, and suspension facts are available. Each
plan keeps its `NativeInlineScalarRecordSelection` and derived continuation
layout together. Both spill construction and lowering consume that plan, so
the two consumers cannot select independent storage representations. The
isolated production-process route module passes after the change. This closes
this representation-consistency defect; it does not retire the remaining
owner-backed paths or complete the broader typed-frame refactor.

## Required implementation boundary

The layout registry consumes source nominal schemas cached against their exact
semantic `TypeId` instantiation by `TypeDefinitionTable`, registered external
nominal schemas, and checked CFG constructors (which remain a consistency
check for constructed values). Source schemas are serialized in CFG artifact
format v10 and rebound to the restored type owner after validating nominal
identity and field indices. A source record used only as a function parameter
therefore retains a checked layout even when no `MakeStruct` exists in the
CFG or after artifact restoration. Source/external schema conflicts are
rejected independent of registration order. Host-owned struct fields receive
the same deterministic offset/width calculation. Scalar values, managed
string/array references, and two-word tagged ABI values remain distinct;
pointer and task values are not misclassified as managed heap roots. The
registry feeds Cranelift preflight/lowering validation and rejects conflicting
or recursively inline shapes before execution. Isolated layout tests and a
VJBlog public-feed Cranelift test pass.

The checked registry is also the owner of the flattened source-type mapping for
every storage word. Lowering and continuation spill code consume this immutable
mapping instead of independently recursing over nominal fields to rediscover
word order. The mapping retains each field's source `TypeId`; the parallel word
kind remains authoritative for scalar, reference-root, and tagged storage.
An isolated layout test checks nested flattening order and the scalar-only
view. Flat scalar/reference frames publish direct reference roots and spill
those words with checked ABI tags. A synchronous, selected construction and
projection path now also keeps recursively flattened scalar/reference records
in typed frames, including nested reference leaves passed to statically resolved
synchronous callees. Parameter-root selection finds the parameter slot's load
across the entire checked CFG, so an initial branch or loop does not silently
disable the ABI. Nested reference records also use caller-owned output frames
for statically resolved synchronous returns when their recursively flattened
words are scalars or managed references. Async nested-reference spills and
tagged records remain owner-backed.

The first runtime-storage slice changed native continuations from arrays of
full `VjValue` records to payload words with an immutable checked slot-tag
layout and per-activation initialization bytes. The call-scoped frame view is
rebound on each entry, generated spill/reload writes payload before publishing
initialization, and root scanning reconstructs only initialized ABI values
while deriving arena identity from the owning execution state. The checked tag
layout is shared across activations of one compiled function; mutable values and
initialization state remain activation-owned. This removes per-slot auxiliary
words and duplicate mutable ABI tags without parking pointers in task records.

Closed nominal records with scalar-only layouts and projection-only SSA uses
now use a Cranelift stack slot for construction and direct checked-offset loads
for projection. A single-write local record may also remain inline across async
suspension when initialization dominates every load and all uses are checked
field projections. Its scalar fields spill into typed activation payload/tag
slots and are restored into a fresh invocation stack slot; no stack address is
stored in the task activation. Cancellation dispatch uses a distinct state for
each suspension site so one site's liveness cannot select another site's
restore path. Entry-block local stores track their record origin by assignment
generation, and aliases resolve to the value stored at that point. A checked
scalar record may flow through a Phi join when all incoming values have proven
inline-record origins and every resulting use stays
within the same projection-only boundary. Multi-origin Phi values are rejected
when live across suspension, and unproven Phi inputs invalidate inline
selection. If any root in a Phi-origin group must remain owner-managed, that
decision propagates to every root in the group so the join never mixes a stack
address with an owner handle. A checked scalar or recursively flattened
scalar/reference `StructReplace` copies its source words into a distinct result
frame and overwrites the validated field span, preserving value semantics
when assigned back to a mutable local. A unique flat scalar/reference record
local may use an entry-block `StructSet`
only when selection proves that one local owns the origin, initialization
dominates every load, and no shared-cell capture or competing local aliases
that origin. Aliased or otherwise unproven `StructSet`, escaping records,
closure captures, and records with tagged fields remain owner-managed. The
unique `StructSet` path mutates only that local's frame; it does not implement
general alias-aware mutation. `StructReplace` supports only checked
scalar/reference word ranges; tagged or otherwise unproven replacements remain
owner-managed.
Safepoint root publication skips the non-heap stack address. Flat records whose
fields are scalar words or managed-reference handles now publish each checked
reference word as an individual heap root. Their async continuation slots use
the source field's ABI tag and validate that tag before restoring the payload
into a fresh frame. Nested records with tagged fields, unproven
reference-bearing updates, and general reference-bearing copy-on-write remain
owner-managed. Isolated interpreter/native tests cover
reference-root survival under allocation pressure, reference spill/restore,
second-suspension cancellation, branch/Phi projection, and existing ownership
regressions, plus scalar and nested-reference `StructReplace` value-copy
preservation and a nested reference projection whose managed string survives
allocation safepoints.

Synchronous functions with flat nominal record parameters containing only
scalar words and managed-reference handles now receive an internal frame
pointer when every proven call target is statically known and the callee uses
that parameter only for checked field projections. An already-inline caller
value is passed directly; an owner-managed value is copied into a caller stack
frame through checked field reads before the call.
Eligible frame-parameter facts propagate to a fixed point through statically
known synchronous forwarding calls, so an intermediate function can pass its
incoming frame address to a projection-only callee without rematerializing
the record.
The callee consumes the frame directly; its safepoint map expands live frame
parameters into their managed-reference roots and never publishes the
non-heap frame address. Entry wrappers, async functions, dynamic targets,
unproven nested reference-bearing records, tagged fields, and unsupported shapes
keep the owner-value ABI. Async continuations never retain these call-scoped
pointers. Mixed uses invalidate the whole record root so one value cannot be
sent as both a frame pointer and an owner handle. Cached native code records
its frame-parameter ABI in the reuse key. Reuse identity also records each
statically known direct callee's typed parameter indices and return-frame mode,
so callers are recompiled when call-graph context changes a callee ABI.
Scalar/reference typed returns are admitted by the corresponding caller-owned
return-frame boundary when their recursively flattened checked layout contains
only scalar and managed-reference words; tagged returns remain outside it.

Synchronous scalar-record returns now use a caller-owned output frame when the
function is statically called and every return value and call result remains
inside the admitted inline-record boundary. The generated callee signature
places the output pointer after the runtime context; the caller allocates the
result frame in its own Cranelift stack activation, passes it to the callee,
and treats that same address as the call result. Every successful return copies
all checked scalar words into the caller frame. Nested records whose complete
flattened layout contains only scalar words use the same ABI: construction
copies the nested span, projection copies the checked child span into its own
typed frame, and return copies the complete flattened range. Parent and nested roots are admitted or
rejected together, so an owner-form nested value cannot be mistaken for a
frame address. This avoids returning a pointer into the callee stack and avoids materializing an owner handle between the
direct call and the next typed-frame operation. Selection is a decreasing
fixed point over the reachable static call graph: functions are removed when
any return value or call result escapes the scalar-frame boundary. Entry
wrappers, asynchronous functions, dynamic targets, tagged records, and
escaping results retain the owner ABI. The compiled-code identity includes
the return-ABI bit. An isolated interpreter/native differential exercises
`makePair() -> Pair` and `makeOuter() -> Outer`, where `Outer` contains a scalar
`Inner`; it stores, projects, and passes the nested value to a projection-only
direct callee. Selector assertions verify both return ABIs are admitted. This
is a scalar-only return slice, not general typed returns or full value-copy
support. A separate flat scalar/reference return path uses the same
caller-owned output-frame shape and roots managed-reference leaves in the caller
after return. A nested-reference return slice separately verifies a parent with
a managed-reference child through a caller-owned output frame and safepoint
pressure; tagged layouts remain on the owner ABI.

Nested scalar/reference-record projections now have an independent stack frame
rather than exposing an interior pointer into the parent. This preserves
value-copy semantics and gives the child a checked frame range. Flattened
scalar/reference words can be spilled and restored across `await`; each word
uses its checked ABI tag, and reference leaves are published as independent
roots. An isolated interpreter/native fixture holds an `Envelope` containing a
`Request` with a managed string across suspension, forces 2,200 string
allocations after resume, and verifies both nested fields. This proves the
bounded single-origin nested reference continuation path, not general
multi-origin Phi, tagged-record, or escaping aggregate behavior. Owner-form
async results remain owner-managed; when a nested projection is passed to a
statically selected synchronous typed-frame callee, the caller recursively
reads checked fields and materializes the child into caller-owned frame
storage. Other isolated interpreter/native subchecks cover nested projection
across suspension, second-suspension cancellation, and owner-form nested
argument materialization. These checks do not extend the ABI to tagged or
general aggregate records.

Records outside these admitted flat scalar/reference paths still use `NativeValueStore`
handles and owner helpers. `StructReplace` remains a checked non-suspending
value-copy path. Inline `StructSet` is limited to a unique non-escaping local
whose origin and load ordering are proven; aliased or multi-origin values stay
owner-managed. Host-owned records receive layouts only when the checked type
store carries their external schema; unregistered host types remain unavailable
for inline representation. These are explicit remaining migration boundaries,
not evidence that the frame refactor is complete. The next implementation work
must bring inline records through general value copies, broader direct-call
operands, tagged return ranges, and general return ranges before retiring the
old owner path. Branch/Phi support remains limited to the
tested no-suspension, projection-only scalar case; a mixed inline/escaping-origin
regression verifies that each join retains one representation. This does not
establish general aggregate Phi support.

## Direct-call boundary

The C++ baseline direct-call path enters a child `ComponentNativeFrame`; its
`finish_call` validates the returned range against the checked result shape and
publishes it into the caller frame. Rust now passes a caller-owned frame pointer
for the bounded synchronous flat scalar/reference parameter case. The target is admitted
only for a statically known synchronous callee whose checked uses remain
projection-only; dynamic, entry, and async paths retain the owner-value ABI.
When the argument is already inline, the call passes that frame directly; when
it remains owner-managed, the caller materializes a checked frame through
typed field reads for the duration of the call. The callee publishes reference
leaves from the frame in its safepoint maps. Mixed frame/owner use invalidates the caller's whole
record root. Direct-call results use a caller-owned output frame for admitted
recursive scalar/reference layouts when every call site keeps the result within
the proven inline boundary; no callee stack address escapes. The compiled-code
reuse identity includes the selected frame-parameter indices, typed-return ABI,
and direct-callee frame contracts. Tagged returns and general owner-form result
publication remain open. Existing
`VjValue` conversion remains at external entry and host/runtime boundaries.
Async calls keep owned continuation storage and cannot retain a caller stack
address.

## Acceptance sequence

Each row is a separate fresh process with its own temporary, cache, output, and
evidence paths. A pass establishes only that row; these are subchecks of the
existing V3-05 module and do not alter the sole ledger denominator.

| Order | Contract | Required evidence |
|---|---|---|
| 1 | Checked type shapes produce deterministic, bounds-checked frame layouts. | Exact offsets/widths for scalar, nested nominal, optional/union, reference, and generic shapes; invalid or recursive unsupported shapes fail before execution. |
| 2 | Nominal value operations use inline frame ranges. | Construction, field read, copy-on-write field update, call/return, and branch/phi preserve interpreter results and do not allocate per-record native handles. |
| 3 | Reference ownership remains correct inside records. | Nested arrays, closures, cells, and strings remain valid; copied records preserve value semantics while referenced mutable objects retain identity. |
| 4 | Continuations and collection use typed roots. | Suspend/resume, cancellation, host safepoints, allocation pressure, and reclamation preserve all live frame references and release dead ones. |
| 5 | Representative service path passes unchanged workload. | VJBlog response replay, database immutability, and clean shutdown under the frozen isolated ARM64 V3-04 contract. |
| 6 | Performance qualification. | Both Rust execution solutions meet the existing V3-05 numeric throughput, startup, p95, CPU/response, and peak-RSS rules against C++ on native ARM64. |

The continuation payload/tag storage slice has isolated correctness evidence
for ABI layout, spill/resume, managed-handle root publication, generated async
suspension with heap values, and helper safepoint snapshots. Closed scalar
record construction/projection also has typed field spill/restore across async
suspension, with site-specific cancellation-state coverage. A separate
interpreter/native differential confirms scalar-only branch/Phi projection in
the no-suspension case. A further isolated differential covers caller-owned
frame-pointer passing for a statically resolved synchronous flat
scalar/reference record parameter, including owner-form materialization and
direct inline passing; see the [V3-05 reference-frame result]
(../plan/evidence/runtime-backend-validation/native-inline-reference-frame-roots-arm64-20261128-r1/result.md).
The isolated differentials cover caller-owned typed return storage for both
synchronous scalar-only records, including nested scalar layouts, and flat
scalar/reference records, with selector assertions and interpreter comparison;
see
`docs/plan/evidence/runtime-backend-validation/native-inline-scalar-record-direct-return-frame-arm64-20261128-r1/result.md`.
These slices do not satisfy the full inline-record operation or V3-05
performance rows.

The flat reference-root implementation, continuation checks, and synchronous
parameter and return ABIs are recorded in the [V3-05 reference-frame result]
(../plan/evidence/runtime-backend-validation/native-inline-reference-frame-roots-arm64-20261128-r1/result.md).
They remain correctness subchecks, not performance acceptance.

The first implementation slice is not accepted as a performance fix by itself.
V3-05 remains open until the final frozen parity acquisition passes every
metric. Intel/x86 is limited to Docker correctness checks and cannot qualify
performance.

R185 did not show parity: the one-pair ARM64 screen measured Cranelift/C++
throughput 0.2316, startup 16.7976, p95 3.5853, CPU/response 4.1896, and peak
RSS 0.8908. Its profile sampled 1,186 nested task-creation occurrences out of
1,711 Cranelift task-tree samples. This is a diagnostic root signal, not a
claim that the scheduler alone explains the measured gap; typed aggregate
operations and collection still require owner-matched evidence. The result is
recorded at
`docs/plan/evidence/runtime-backend-validation/vjblog-rust-cpp-async-typed-parameter-frame-arm64-20261129-r185/result.md`.

## Product disposition

The change belongs in the Rust Cranelift backend because the measured gap is in
its checked-CFG execution representation, not in a VJBlog-specific service or
standard-library function. It benefits backend and automation workloads by
keeping typed value operations within generated execution while retaining
explicit ownership at effect boundaries. The extra complexity is a shared
layout/root contract across code generation, continuations, and collection;
the isolated acceptance rows above bound that cost. Current measurements are
diagnostic only, so no speedup is claimed before V3-05 passes.
