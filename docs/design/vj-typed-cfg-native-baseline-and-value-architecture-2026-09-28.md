# Typed CFG Native Baseline and Value Architecture

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status (updated 2026-09-29): Candidate architecture with an incomplete Rust Cranelift prototype. Native ABI v3 defines the resumable frame and checked host-result type contract. A runtime-owned `NativeActivation` creates a call-scoped `VjNativeFrame` view over separate argument and continuation-slot storage. Native task continuations live in the shared scheduler. The generated state machine uses CFG liveness to spill and restore live Int/Bool locals and SSA values across `Suspend`/`ResumeValue`. Statically resolved async calls create native child tasks through the same task owner; task arguments are rebound from activation-owned storage on every step. An end-to-end regression test covers a parameterized child that awaits a host task while its parent awaits the child. Product tests also cover host completion, errors, cancellation, and cold/warm artifact execution. Artifact restoration remaps CFG value types before execution. The native lowerer remains incomplete: it rejects module initialization/globals, aggregate and closure operations, non-scalar live values across suspension, enum matching, and host nominal results. Checked function identities now propagate through local stores, loads, and same-target phis. For a mutable local with multiple statically enumerated targets, generated code dispatches by function ID among synchronous, non-capturing functions with supported signatures; known direct-call function arguments propagate into function-typed parameters; runtime indexing, arbitrary callable values, and captured closures remain unsupported. `NativeValueStore` is owned by `ExecutionState`; collector traversal traces runtime-value handles in parked native continuation slots and scoped host-helper argument/frame roots; focused regressions prove nested closure/cell survival and later reclamation. A shared execution-owner closure allocator validates typed captures and passes a forced-collection test, but generated `MakeClosure` lowering and invocation do not yet use it. Synchronous CFG safepoint liveness drives generated stack-linked root records at supported calls and string-literal allocation helpers. Immutable string literals lower to owner-scoped handles and transfer through typed host-call arguments. Arbitrary dynamic managed values and generated-code closure invocation remain unimplemented/unproven. The current A Release library suite is 223/226, with the same three unsupported-feature failures. The last recorded A CLI suite was 14/68; it has not been rerun for this slice. Ordinary CLI regressions cover local storage, a same-target conditional merge, and dispatch between two checked local targets and through function-typed parameters. Indexed middleware calls, module globals, dynamic aggregates, and non-scalar continuations remain part of the application coverage gap, so no A performance metric is qualified. The latest matched Rust B 16-route replay measured 2.033x Node CPU per validated response (95% CI 1.994–2.060); the point estimate remains above target and full-app equivalence is Unknown. The broader value/heap integration contract is recorded in [Native Runtime Values and Root Contract](vj-native-runtime-values-and-roots-2026-09-29.md).
Scope: Replace per-instruction CFG interpretation with typed native execution. Keep the current complex-value ABI while measuring this change; evaluate a copyable, precisely traced value representation only from the residual profile.

## Candidate design

The leading candidate is to compile the checked typed CFG to a fast native
baseline, initially evaluating Cranelift as one code-generation backend. The
checked CFG remains the only executable semantic input. Statically known
`Int`, `Bool`, and `Float64` values remain unboxed in machine registers and
native stack slots. Dynamic and aggregate values cross explicit runtime helper
boundaries using the current `RuntimeValue` ownership contract. User-defined
calls, control flow, module initialization, host effects, errors, and async
continuation state all have explicit native/runtime ABIs. Every CFG operation
is lowered or compilation fails; the baseline never falls back to the
instruction interpreter operation-by-operation.

This candidate targets the measured repeated dispatch cost and unboxed scalar
execution. Cranelift is the first backend to validate this design, not an
assumption that Rust or Cranelift is inherently faster than C++ or LLVM.
Allocation and clone/drop samples remain follow-up hypotheses; this experiment
intentionally leaves their representation and collection policy unchanged so
native-lowering impact can be measured independently.

No permanent backend or value ABI has been selected. The
[execution bottleneck solution review](vj-execution-bottleneck-solution-review-2026-09-28.md)
compares a native baseline, interpreter changes, tiered and trace JITs, and
AOT/artifact execution. It also treats value representation as an independent
decision gate because the current profile does not isolate its exclusive cost.

## Prototype evidence

The Rust `solution-native-baseline` feature uses Cranelift JIT and is selected
at build time. In addition to scalar CFG and supported direct/host calls, it
lowers constrained `Suspend`/`ResumeValue` state machines and routes native
continuations through the shared production task scheduler. Statically
resolved async calls create child native tasks with Int/Bool arguments. A
product-path test runs a parameterized child that awaits a prelude `fetch()`
task while its parent awaits the child; CFG liveness preserves the child's
parameter across suspension. Host task success, failure, cancellation, and
warm-artifact replay are also covered. Module initialization/globals, closure
and aggregate operations, non-scalar live values across await, enum matching,
and host nominal returns are still unsupported. Unsupported
operations produce explicit compile errors without interpreter fallback. At the earlier prototype milestone, the
Release library suite was 209/212 and the CLI suite was 9/63. The route gate has not
passed, so no A performance conclusion is available.

The runtime owner extraction has started. `Interpreter` now delegates mutable
heap, task, global, callback-root, cancellation, initialization, and parked-call
state to `ExecutionState`; immutable program/function indexes and the host
adapter remain on the interpreter facade. Host calls from B now go through
`ExecutionState::call_host`, which builds the same task/heap/callback capability
context from that owner. This creates the first reusable boundary for a native
dispatcher. The initial versioned ABI types now live in
`engine/include/vj/native_abi.h` and `engine/src/native_abi.rs`: fixed-layout
value/status records, source spans, checked host-function indices, and a
generic callback signature. Rust layout tests pass, and the header's static
assertions compile under both C11 and C++20. This establishes layout only;
generated code does not call the dispatcher yet, and no dynamic
`RuntimeValue` conversion or handle validation is implemented.
After this extraction and the shared host-dispatch method, the B Release test
suite passes 192 library tests, one binary test, and 60 CLI integration tests.
The current B binary has since been rebuilt, hashed, and measured through both
the ordinary 16-route source lane and a same-binary category-route replay; its
current results are recorded below and in the five-solution stage report.

## Evidence that selects this experiment

The latest matched Rust B 16-route source-cold replay used 10 interleaved
pairs and validated every status, response body, required header, and
execution identity. VJ reached 10,978 requests/second versus Node's 15,050;
CPU per valid response was 0.154 ms versus 0.076 ms, a 2.033 ratio (95% CI
1.994–2.060). The point estimate is above the 2.0 gate and its interval
straddles the threshold. First-health readiness was 25.628 ms versus 61.324
ms, so this measured route slice has no startup deficit. Full-app equivalence,
first business response, warm artifact, and peak/steady memory remain Unknown.
See the matched paired replay (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/solution-rust-b-block-loop-16routes-revalidated-2026-09-29-raw.json`)
and [variant scorecard](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md).

## Required backend/session ownership boundary

Source inspection on 2026-09-29 found that the former backend seam was too
narrow for a production execution variant. `ExecutionBackend::execute_entry`
selected only the initial entry call. On B/C, the long-lived host-event loop
remains in `Interpreter::run_entry_to_completion`, which directly invokes
retained VJ callbacks through interpreter frames, advances interpreter tasks,
observes task outcomes, and completes HTTP requests. Consequently, extending
Cranelift's CFG lowering with `Suspend` alone would not move the measured
request path to native execution: HTTP route closures would still re-enter the
interpreter.

An initial code slice now replaces that factory with
`ExecutionBackend::create_session` and `ExecutionSession::run_application`. The
associated session type uses compile-time dispatch without a boxed trait
object or heap allocation. The selected session remains alive for the complete
call; B and C wrap the interpreter session, while A creates a native session
object. A now owns one `Interpreter`, so it shares runtime state, host linking,
callback completion, and the host-event pump. Its native entry may return a
checked `Task<T>` and use the same root completion path. Integration tests
cover host completion and a native child task awaiting host work. Generated
native continuations park and resume through the shared scheduler; scalar
locals and SSA values are spilled according to CFG liveness. Warm artifact execution also exposed
and fixed stale CFG operand type identities during artifact restoration. A
still lacks broader operations: module initialization,
globals, closure callbacks, aggregates, non-scalar live values across await,
enum matching, and host nominal results. At this historical implementation milestone, the Release library suite was
209/212 and the CLI suite was 9/63. Current suite status is maintained in the
stage report. No performance result is claimed for this implementation.

Variant A therefore requires a session-level engine boundary, not another
entry-call adapter. A session must retain the selected engine and its compiled
code for the full application lifetime, own entry startup and host-event
dispatch, invoke retained closures, resume task continuations, and complete
host requests. The shared runtime remains the single owner of globals, heap
objects, callback roots, cancellation scopes, task identity, and host
capabilities. Task records must own an engine-neutral continuation variant so
the scheduler can park and resume interpreted or native frames without
retaining pointers into a call-scoped ABI frame. Native activations must carry
stable declaration/closure identity and validated runtime-owned slots; code
modules must outlive every activation that references their entry point.

The native engine must compile every reachable operation needed by startup,
module initialization, route registration, callback bodies, and request
handling before any program side effect. Unsupported reachable operations
must produce a compile diagnostic; the product path must not dispatch those
operations to `Interpreter`. The same session contract is the prerequisite
for comparing native baseline, tiered JIT, and trace JIT on the actual
VJBlog workload. A separate entry-only scalar benchmark cannot satisfy this
gate.

Implementation order:

1. Replace the entry-only selection seam with a session contract that includes
   application startup, host events, retained callback invocation, task
   advancement, and completion delivery. Keep B behavior unchanged and run its
   full semantics suite before proceeding.
2. Move task continuation ownership from `Option<ExecutionFrame>` to an
   engine-neutral continuation enum. Preserve the current task owner, GC root
   traversal, cancellation propagation, hot async-call behavior, and single
   settlement invariant.
3. Add native closure environments, dynamic-value handles, host-call results,
   and resumable async activation lowering behind the ABI. Use owner-validated
   handles rather than embedding Rust pointers in generated code.
4. Route the ordinary VJBlog source lane through that native session, verify
   the complete route response contract, then run the uninstrumented paired
   benchmark and a separate profile. Record each variant's own build identity
   and artifact hash.

The mainline application workload is the semantic gate for this boundary.
Scalar CFG tests validate code generation but cannot qualify Variant A or
establish a performance result.

A separate earlier 250,000-request diagnostic used the same response-contract-v2 data
and 16 routes. It validated all 250,000 responses (187,500 status 200 and
62,500 status 404) and measured 8,929 requests/second and 0.180 ms CPU per
response. This one-run profile is attribution evidence, not a VJ/Node score.
During an 8.784-second, 1 ms Time Profiler capture, the VJ main thread accounted
for 63.0% of sampled running CPU time, the host-services thread 20.2%, and five
SQLite workers together 16.8%. Among 3,712 main-thread samples with recorded
stacks:

| Leaf sample | Samples | Share of main-thread samples with stacks |
| --- | ---: | ---: |
| CFG interpreter `run_frame_until_suspend` | 727 | 19.6% |
| Allocator entry frames (`malloc` and `free` families) | 1,040 | 28.0% |
| `RuntimeValue` clone and drop glue | 370 | 10.0% |
| SipHash | 150 | 4.0% |

The call chains tie many observed allocations and drops to `ExecutionFrame`,
`RuntimeValue`, argument-vector construction, string conversion, and JSON
materialization. The earlier profile also demonstrates that host-service and SQLite
CPU are meaningful secondary costs; an execution-backend replacement alone
cannot assume those costs disappear. The trace is diagnostic and 4,523 main-
thread samples lacked a captured backtrace, so leaf shares describe only the
stack-bearing samples. Full raw data is retained in the
profile summary (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/current-owner-thread-profile-diagnostic-raw.json`),
Instruments recording (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/current-owner-time-profile-2026-09-28.trace`),
and validated 250,000-request run (unavailable retained target: `../plan/evidence/vjblog-public-routes-2026-09-28/current-owner-250k-request-diagnostic-raw.json`).

Using the latest matched paired medians, CPU must fall from 0.154 ms to at
most 0.152 ms per response to reach the 2.0 gate, a 1.3% total reduction. An
eight-second sample of the exact repaired binary during 250,000 validated
category responses places `run_frame_until_suspend` at the top of 1,352/3,440
main-thread samples (39.3%). The process-wide top-frame table also includes
allocator, `RuntimeValue` clone/drop, free, and SipHash samples. These counts
are not exclusive CPU shares, so an owner-only reduction estimate is not
justified. Native lowering should first remove per-operation CFG dispatch,
then use paired benchmarks and a new profile to determine whether value
representation or host/database work becomes the next limit. See the
[current profile record](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md#variant-b-repaired-iterative-dispatch-cpu-profile-diagnostic-only-2026-09-29).

At cold source, the current VJ first-health median is 20.498 ms and Node is
60.649 ms. The initial 2.0 startup ceiling for this workload is about 121.3
ms, leaving about 100 ms over the current median for additional startup work
before the gate.
This headroom must be measured rather than consumed by assumption. Validated
warm-artifact startup and first non-health business-result timing remain
Unknown.

## Mature mechanisms and tradeoffs

V8's Sparkplug translates already checked interpreter bytecode to baseline
machine code in a fast pass. It keeps a compatible frame shape and shares
complex operations through builtins; this removes bytecode decode and dispatch
without reimplementing every semantic operation in generated code. VJ adopts
that separation: typed CFG removes source-level work, native operations handle
statically known control flow and scalars, and explicit runtime helpers own
complex dynamic/host operations. VJ does not copy V8's tier stack or frame ABI.
Source: [V8 Sparkplug](https://v8.dev/blog/sparkplug).

Go lowers typed SSA through machine-dependent operations, register allocation,
and explicit stack layout. This demonstrates that checked types and value
liveness can flow into executable machine code instead of being rechecked at
each dynamic interpreter operation. VJ's CFG value IDs, typed operands, dense
local slots, block parameters, and liveness form the input contract for that
lowering. VJ does not copy Go's source or runtime semantics. Source: [Go
compiler pipeline](https://go.dev/src/cmd/compile/README).

Cranelift provides a target-independent code generator and separate JIT and
object emitters. Its JIT module emits code into the current process, while its
object module emits target-native object files. That gives VJ one lowering
implementation to test ordinary source-JIT execution and a future
validated-artifact path. Cranelift's JIT code has explicit module lifetime:
function addresses are invalid after the owning JIT module frees its memory.
The `JITModule` API is not stable at the Rust API level, so VJ must pin a tested
version and keep it behind a small internal backend boundary. Sources:
[Cranelift documentation](https://github.com/bytecodealliance/wasmtime/blob/main/cranelift/docs/index.md),
[JIT module lifetime](https://docs.rs/cranelift-jit/latest/cranelift_jit/struct.JITModule.html),
and [Cranelift IR](https://github.com/bytecodealliance/wasmtime/blob/main/cranelift/docs/ir.md).

LLVM ORC offers eager and lazy function materialization, concurrent
compilation, and code-resource tracking. It is a viable alternative if
Cranelift's code quality or object/JIT facilities fail the measured gates, but
it introduces LLVM's larger toolchain, native integration, and runtime
dependency surface. A first Cranelift experiment could test a small baseline
compiler against cold-start headroom and the CPU gap before accepting that
integration cost. The comparative review records Cranelift and LLVM ORC as
options, not selected backends. Sources: [LLVM ORC design](https://llvm.org/docs/ORCv2.html)
and [LLVM per-function lazy compilation](https://llvm.org/docs/tutorial/BuildingAJIT3.html).

## Component boundaries and interfaces

### Checked program and native module

`CheckedProgram` owns resolved declarations, canonical types, module order,
typed CFG, source spans, and runtime type descriptors. The native backend
borrows or owns a validated immutable view of this program; native code cannot
retain session-only IDs beyond the program lifetime.

`NativeModule` owns the Cranelift module, declaration-to-native-function map,
source maps, host symbol bindings, and executable-memory lifetime. It is
published only after every requested definition is compiled and linked
successfully. Compilation failure publishes no callable entry and executes
no VJ module initializer. The module cannot be destroyed while any native
frame is active.

`NativeCompiler::compile(&CheckedProgram, &HostAbi) -> Result<NativeModule,
CompileError>` is the only transition from checked CFG to native code. It does
not parse source, resolve names, perform type inference, or run effects.
Generated code is an implementation detail of the ordinary product runner,
not a benchmark flag or a separate application API.

### Native calling convention and failures

Each typed function receives a hidden `ExecutionContext*`, typed positional
arguments, and an optional closure environment. `Int`, `Bool`, and `Float64`
arguments/results use native scalar types according to the checked signature.
Other values use the internal tagged `VjValue` ABI. Direct calls target a
compiled function symbol; indirect calls carry a checked signature and runtime
function/closure identity. The module entry thunk converts from the CLI's
owned argument/result boundary.

Generated functions return an explicit `VjStatus`. Runtime errors are written
to a rooted context error slot with source span and error kind; Rust panics and
exceptions never unwind through machine code. Host helpers use stable
`extern "C"` signatures, owned arguments/results, and explicit status values.
No generated function calls a Rust function through an undocumented Rust ABI.

Every CFG operation and terminator must have a lowering or an explicit compile
diagnostic. The backend cannot silently fall back per instruction to the old
interpreter. Function, closure, host-call, module-init, return, throw, and
cancellation semantics must remain observable as defined by the checked CFG.

## Runtime context and cross-language value ABI proposal

### Source constraints

The current `HostFunctions::call` contract accepts and returns owned
`RuntimeValue` values. It also receives `HostCallContext`, which borrows the
interpreter's task arena, type store, managed heap, closure roots, callback
roots, and cancellation state. A generated function cannot safely call this
method through a Rust trait-object pointer: the trait object is a Rust-specific
fat pointer, and the context is currently assembled inside `Interpreter`.
Passing a `RuntimeValue` enum across a C ABI would also depend on Rust's
unstable enum layout. These are ownership and ABI design constraints, not a
Cranelift limitation.

### Proposed owner boundary

Extract mutable execution state from `Interpreter` into one runtime-owned
`ExecutionState`. It owns task state, heap/root state, callback registrations,
module state, and any continuation frames. The selected backend borrows this
state for one entry execution. `NativeExecutionContext` is a short-lived
invocation view containing an opaque pointer to that owner, the host adapter,
the checked program's immutable descriptors, and the current source location.
Only the Rust runtime dereferences the opaque pointer. Generated code receives
it as an opaque machine word and never reads Rust object layouts.

This extraction must preserve a single serialized owner for task transitions,
host event delivery, root updates, and collection safepoints. The context may
not escape the invocation, cross a worker thread, or outlive the program and
host adapter it references. Host I/O workers continue to exchange owned
`HostValue` data and stable callback/task IDs, never native stack pointers or
managed-heap addresses.

### Proposed value and status ABI

Use a versioned, fixed-layout `#[repr(C)]`/C-compatible `VjValue` record for
values that cross native helper boundaries. The initial candidate is a 16-byte
record: a 32-bit tag, 32-bit auxiliary field, and 64-bit payload. Null, Bool,
Int, and Float64 are immediate. Strings and aggregates contain generation-
checked handles into the runtime-owned heap; host callables and functions use
runtime-validated identities; tasks use owner-validated task handles. This is
an internal compiler/runtime ABI, not a public embedder ABI. The layout and
tag values are versioned and included in compiled-artifact identity.

Generated operations that remain native keep typed scalar parameters and
results in machine registers. At a runtime boundary they write scalar values
into stack-local `VjValue` records; heap values are copied as handles. The
runtime validates tag, generation, owner, and expected checked type before
using a handle. The helper owns any newly produced heap value until it writes
the result record; the caller owns the result record afterward. No borrowed
pointer into a growable vector, Rust enum, or movable object payload crosses
the boundary.

Every helper returns a fixed-width `VjStatus` (`Ok`, `Failed`, or `Pending`).
On `Failed`, the context owns a structured error containing kind, module,
source span, and message payload; no Rust panic or C++ exception may unwind
through generated code. A `Pending` result is valid only for an operation with
an explicit async continuation contract. The first synchronous helper set
must not claim support for suspension.

### Host dispatch ABI

The generic host-call helper receives `(context, host-module-index,
function-ordinal, arguments, argument-count, result)`, where argument and
result pointers refer only to live `VjValue` records for the duration of the
call. The pair of numeric indices comes from checked `HostFunctionId`; source
names are not looked up at runtime. The helper reconstructs owned
`RuntimeValue`s or the eventual managed-value equivalent, constructs the
appropriate host-call capability context, invokes the linked `HostFunctions`
adapter, validates/converts the result using the checked signature, and writes
the result record. Host errors become structured runtime errors with the
original call-site span. This single conversion boundary must serve all host
modules and signatures; scalar-only special host paths do not count as the
native host ABI.

Host capability construction must move out of interpreter-only methods before
the JIT can invoke this dispatcher. The API must explicitly carry access to
task creation/closure, external nominal construction, heap roots, callback
registration, and cancellation scope, while denying unrelated interpreter
internals. Every retained closure or task must add a registered runtime root;
release or settlement removes it through the owner. Host adapter calls remain
on the runtime owner thread unless a future contract explicitly transfers
owned data to a worker.

### Async entry and failure boundaries

Synchronous generated functions use the typed native calling convention and
may call the generic helper for dynamic or host operations. Async functions
must compile to resumable state machines: the initial call and every resume
return a tagged ready/pending/failed outcome, and a pending frame stores its
resume block, live scalar spills, live `VjValue` roots, cancellation scope,
and exactly-once completion state. The scheduler alone decides when a frame
resumes. It must reject duplicate wakeups, preserve host failure identity,
and release roots on success, failure, or cancellation. Do not disguise an
unsupported async function as a synchronous host error or execute it through
an interpreter fallback.

Compilation, host linking, and module initialization are separate failure
phases. Compile/link every required native symbol before running user module
initializers. Publish no callable module if lowering or linking fails. Runtime
failure records the current generated source span and stops further effects
according to the same checked CFG semantics as the interpreter.

### Migration and acceptance sequence

1. **Implemented ABI v3 layouts and synchronous entry adapter:** define the C
   header and Rust mirror for `VjValue`, `VjStatus`, source spans,
   host-function identities, the host callback signature, and
   `VjNativeFrame`/`VjNativeStepFn`. Rust layout tests and C11/C++20 header
   compilation validate the declared layouts. Generated synchronous entries
   now read typed arguments and write results through `VjNativeFrame`;
   resumable step states, dynamic-value conversion, callback execution, and
   end-to-end async ABI tests remain open.
2. Extract `ExecutionState` and route B host calls through its shared owner.
   This structural slice is implemented; its current full B Release suite
   passes. Requalify the VJBlog response contract after any benchmark claim.
3. Implement one generic C-ABI dispatcher over the host contract and test
   all host modules, scalar and aggregate arguments/results, failures, task
   operations, nominal values, and callback roots through the ABI harness.
4. Implement managed-value conversion and safepoint root registration. Test
   stale/foreign handles and collection while native frames and callbacks are
   live.
5. Route the A native backend through this same dispatcher. Differentially
   compare every supported checked CFG operation and host effect against B.
   Expand support to the complete VJBlog dependency graph; require identical
   route response checks before the A benchmark is eligible.
6. Implement and qualify the asynchronous state-machine ABI independently.
   Only then may A claim complete product semantic coverage.

The proposal is not implemented by documenting it. Until the ABI and owner
extraction pass these gates, host calls, managed aggregate operations, and
async execution remain unsupported by A and all corresponding A performance
metrics remain Unknown.

### Separate follow-up: `VjValue` and unified managed heap

This proposal is not a prerequisite for or part of the first native-baseline
experiment. The current `RuntimeValue` enum stores immediate values with Arc-backed
strings, byte buffers, arrays, objects, structs, and enums, while closures and
mutable cells use a separate tracing heap. That mixes reference counting with
tracing and makes ordinary copies, frame destruction, and aggregate creation
visible in the profile.

The replacement `VjValue` is a fixed-width, copyable tagged value with a
64-bit payload. Immediate tags encode `Null`, `Bool`, signed 64-bit `Int`, and
IEEE-754 `Float64` bits directly. Heap-backed tags carry a generation-checked
`HeapHandle`; function, host callable, and task tags carry identities validated
against the active program/runtime. A heap object header carries the nominal
type/variant metadata required by the language. Runtime type descriptors are
not embedded repeatedly in native scalar values.

One precise, non-moving heap owns strings, bytes, arrays, objects, structs,
enums, closure environments, mutable cells, and any additional VJ-managed
aggregate. `VjValue` copies are plain bit copies; no Arc clone/drop or
reference-count cycle strategy exists in the execution ABI. Aggregate
mutation and array append preserve current value semantics: immutable values
are shared by handle; a mutation creates a new aggregate when aliases must
remain unchanged; captured mutable bindings update a managed cell. Host
resources such as database pools and sockets remain separately owned runtime
resources and are not placed in the VJ object heap.

`HeapHandle` is `(slot, generation)` and stale/cross-runtime handles fail
before dereference. Heap slots do not move while live. Unsafe memory access,
if required by the allocator, is confined to the heap implementation; the
compiler and generated code manipulate validated handles, never Rust pointers
to movable container storage.

The collector traces globals, module state, active interpreter/native frames,
parked callers, saved async continuations, ready/waiting/settled tasks,
closure cells, host callbacks, temporary constructor roots, and explicitly
retained embedder roots. Collection runs only at documented safepoints. Native
activations register a shadow root frame containing live `VjValue` handles;
scalar machine registers are not scanned because they cannot contain heap
references. The code generator emits root stores/clears using CFG liveness and
the same safepoint map contract as the interpreter during migration.

This heap and value design removes aggregate Arc reference counting but adds
handle validation and explicit root maintenance. Slot indirection, collection
frequency, pause time, and memory overhead must be measured. NaN boxing and
direct object pointers are excluded from this candidate design because
they complicate portability, pointer validation, and GC rooting before there
is evidence that the fixed-width tagged handle is insufficient.

### Async tasks and suspension

#### Scheduler-to-backend boundary (source audit, 2026-09-29)

The current ownership boundary is not yet backend-neutral. `ExecutionState`
owns the task arena, ready queue, suspension-liveness map, globals, managed
heap, and now the shared declaration/closure identity indexes. The duplicate
function indexes were removed from `Interpreter`, so interpreter task lookup
and backend runtime lookups resolve through the same owner. `Interpreter` still
owns task advancement, await-cycle detection, execution-function dispatch,
and nested async activation-frame construction. `ExecutionState` validates
function identity, creates runnable interpreter tasks and already-running
async-child task records, settles outcomes, schedules their waiting
interpreter frames, and guards/drains the shared ready queue. `RuntimeTask`
stores a `TaskContinuation`; interpreted continuations contain an
`ExecutionFrame`. Under native features, a native activation variant now has
unit-tested root-safety and dependency-wakeup behavior. When a dependency
settles, the wake path clears the activation's previous `awaited_task` handle
before storing the outcome; `RuntimeTask::waiting_on` is the scheduler's owner
of that dependency while parked. A focused test verifies this transfer and
that the resumed activation is root-safe. The production `advance_task_inner`
still executes only `ExecutionFrame` and rejects a native continuation as
invalid control flow. `NativeBaselineSession` now owns one `Interpreter` for
the full session lifetime; that interpreter owns the shared `ExecutionState`,
host link, task arena, callback state, cancellation state, and host-event
completion pump. A native entry can return a checked `Task<T>` and complete it
through the same root pump; an integration test verifies a host task settling
to its checked result with one host link. Keeping compiled Cranelift modules
alive is required because a parked native activation can only resume through
code owned by that module. The native ABI packs the owner-local task slot and
32-bit generation into the payload; decoding validates the handle against the
active task arena, and released slots cannot be mistaken for a new task. This
earlier ownership audit preceded the native scheduler integration and
child-task implementation documented above. The current implementation steps
native continuations in the production scheduler and creates statically
resolved async child tasks; dynamic closures and broader runtime values remain
open.

The selected boundary is one runtime scheduler with interchangeable
continuation activations:

1. Store a `TaskContinuation` in each task record. It owns the function
   identity and exactly one activation variant: checked-CFG interpreter state
   during migration, or a native activation containing `resume_state` and
   runtime-owned `VjValue` continuation slots. It must not store pointers into
   temporary call argument arrays.
2. Give each execution engine one step operation returning `Ready(value)`,
   `Pending(awaited_task, resume_metadata)`, or `Failed(error)`. The engine
   reports an outcome; it does not settle tasks or enqueue waiters itself.
3. Keep task identity/generation checks, result-type validation, cancellation,
   wait-cycle rejection, exactly-once wakeup, ready-queue transitions, and
   terminal root release in the scheduler. A native `Pending` result is
   decoded and validated by that same owner before the activation is parked.
4. Compile static resume metadata per async function: resume-state to CFG
   block, awaited result type, source span, and the liveness-derived set of
   continuation slots. The scheduler restores the settled value into the
   activation and schedules a later step; resuming a continuation must not
   execute inline inside the settlement callback.
5. Make native invocation helpers part of the runtime-owner contract. A native
   direct call to an async VJ function must ask the owner to create the child
   task and return its validated task handle; it must not call a second
   scheduler or bypass cancellation inheritance.
6. Extend the collector root visitor over both activation variants. Native
   heap/task handles are validated against the owning runtime context, and the
   liveness metadata determines which continuation slots remain roots while a
   task is parked.

The ownership migration is partial: declaration/closure indexes, task-record
creation, settlement, and waiter scheduling now belong to `ExecutionState`.
Nested async frame construction and task stepping remain in `Interpreter`, and
waiter restoration assumes an `ExecutionFrame`. Moving the activation
representation and step boundary remains required before native code can
participate.

The implementation gap is concrete in the current source: the native ABI
wrapper accepts only `resume_state == 0`; native CFG lowering handles jumps,
branches, and returns but rejects `CfgTerminator::Suspend`; and
`advance_task_inner` treats `TaskContinuation::Native` as invalid control flow.
Therefore the frame layout and wakeup bookkeeping are scaffolding only. A
working native async path needs all three transitions together: emit a pending
step with typed awaited-task metadata and live-value spills, restore a settled
outcome into a valid resume state, then invoke the retained compiled function
from the owner scheduler and settle or re-park the task. Changing only one of
these layers cannot make native suspension work.

This follows the separation visible in mature runtimes without copying their
threading model: Go protects goroutine stack/state transitions in its runtime
[`g` state](https://go.dev/src/runtime/runtime2.go); Swift models suspension as
a continuation that is resumed once and then rescheduled by the executor
([SE-0300](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0300-continuation.md),
[structured concurrency](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0304-structured-concurrency.md)).
VJ keeps its existing serialized task owner initially. The transferable rule is
that generated code returns a typed step outcome while the owner controls
parking and resumption. The current ABI v3 frame and interpreter scheduler do
not implement this contract yet.

The scheduler remains a single serialized owner for task state, host-event
delivery, and heap safepoints during the first backend. This is a bounded
implementation decision, not a conclusion that a single owner is always
optimal. The current profile gives the main thread the largest CPU share, but
host-service and SQLite work already consume about 37% of process CPU. The
native baseline must first reduce owner work before a scheduler redesign is
considered.

An async native function returns an explicit `TaskOutcome`: `Ready`, `Pending`
with a resume-state identity, or `Failed` with a VJ error. At suspension,
generated code stores every CFG-live dynamic handle in a continuation-owned
frame and releases no object still reachable from that frame. Native scalar
locals live across suspension are spilled using typed continuation slots.
Resume enters the same compiled function at the CFG resume block, restores
those values, and consumes exactly one host/task result. Duplicate wakeups,
cancellation, failure, and task settlement remain serialized by the existing
state machine until their behavior is implemented by the new owner.

### Artifact path

Cold-source `vj run app.vj` uses the same checked CFG and selected native
backend as every other application. Its timing includes compilation and
linking. The first baseline implementation may JIT into process memory for
the source path.

The validated-artifact path could use Cranelift's object emission or another
measured native artifact format, with target triple, CPU features,
compiler/runtime ABI, source/dependency identity, and host ABI version
validated before user effects. Artifact generation, validation, mapping/linking,
and execution are reported separately. Ordinary `vj run app.vj` selects a
valid artifact according to the final product policy; there is no prepared
benchmark command or hidden cache credit. Cold-source and warm-artifact
results remain separate gates.

## Migration sequence and removal gates

1. Freeze the native module, helper, function-call, async continuation, and
   code-lifetime contracts while retaining the current complex-value ABI.
2. Implement Cranelift lowering from the checked CFG for scalar operations,
   branches, calls, aggregate helpers, and module initialization. Differentially
   compare native and interpreter behavior during tests, including failures
   and source spans. Do not report a performance result from a subset or
   microbenchmark.
3. Implement native host calls, indirect/closure calls, async resume,
   cancellation, GC safepoints, VJBlog HTTP/SQLite semantics, and shutdown.
   The ordinary `vj run` product selects native execution by default once the
   complete replacement contract passes.
4. Run the full engine/CLI semantic suite, full VJBlog differential response
   contract, long-run task/memory tests, and ten or more interleaved paired
   benchmarks for cold source and validated artifacts. Report startup,
   first valid business response, throughput, p95, CPU per valid response,
   peak RSS, steady RSS, compile time, code size, and measurement ranges/CIs.
5. If the qualified native result still misses the CPU or memory gate, capture
   a fresh profile and evaluate the separate `VjValue`/heap proposal against
   the measured residual costs. Do not combine it with the baseline A/B.
6. Delete replaced interpreter execution paths and transitional adapters after
   the native owner passes. Retain any `RuntimeValue` representation still
   required by the explicit helper ABI; evaluate its replacement separately.
   If Cranelift cannot pass the measured gates, compare a different native code
   generator using the same ABI and workload; do not restore an interpreter as
   a permanent alternate backend.

## Acceptance for the experiment

The first performance-bearing milestone must run the same fixed VJBlog routes,
fixture, concurrency, request count, and ordinary source command as the
current qualified baseline. All response and lifecycle checks must pass.
The native baseline is useful only if the uninstrumented current Release build
reduces CPU per valid response toward 0.148 ms or below without pushing first
health, all-path readiness, p95, or memory outside its own gate. A failed
measurement updates the cost model and design; code generation itself is not
performance credit.

This document selects an implementation experiment. It does not claim the
greenfield runtime, language coverage, ordinary warm-artifact path, full-app
parity, or Node performance floor is complete.
