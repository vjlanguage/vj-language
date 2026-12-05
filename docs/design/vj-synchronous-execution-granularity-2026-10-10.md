# Synchronous Execution Ownership and Granularity

Status: the initial shared nonallocating synchronous owner is implemented and
validated on the ordinary macOS ARM64 product. Source CPU falls 25.08% on the fixed
telemetry workload; the remaining CPU gap is 10.02× Node. Allocating operations and
typed native effect exits remain unfinished. The evidence and proposal below retain
the reasoning that preceded this replacement.

## Evidence and the corrected interpretation

The ordinary source CPU median changed from 0.399076 to 0.380886 ms/valid response
in the unchanged three-round telemetry comparison. Paired Node is 0.028445 ms
(13.39×). The improvement is 4.56% against the immediately preceding version and
only 2.23% against the older literal checkpoint, with overlapping round ranges.
An emitter correctness result cannot explain the remaining application CPU gap.

Two post-integration period-1024 diagnostic/control pairs retain approximately:

| Region | Scopes per timed valid response | Meaning |
| --- | ---: | --- |
| Historical `scalar` phase | 3147 | Whole activation advances, not scalar opcodes |
| Literal | 709 | Runtime literal loads, already pooled |
| Record read | 691 | Canonical component field reads |
| Tagged | 389 | Variant/optional operations |
| String Host | 784 | Synchronous String operations |
| Managed call / return | 152 / 153 | Logical managed call and return handling |

The counts include startup and qualification; normalization is approximate, not a
timed-only census. Inclusive phases overlap. Profiling perturbs CPU by 8.28–10.70%;
all diagnostic scores are excluded. Clock subtraction is a sensitivity, not an
unbiased correction. No exclusive CPU share or complete root cause is proven.
See the [paired intervention](../plan/evidence/component-baseline-product-performance-stage-1791588246788647000/derived-comparison.json) (unavailable)
and [post-integration diagnosis](../plan/evidence/component-baseline-phase-diagnostic-1791588567291502000/attribution-comparison.json) (unavailable).

Current source confirms the structural path:

1. `ComponentActivation::advance` stops for each literal, aggregate and Host opcode.
2. `ComponentExecutionSession::drive` checks heap, Task and environment collection
   state before each advance, accounts its budget, selects an action owner and
   completes one result.
3. Aggregate/Host completion authenticates ownership, resolves arguments, computes
   the result and publishes it through activation/frame completion.
4. The next advance reacquires the frame lease. The new native handoff additionally
   reenters reference execution to consume and select the boundary opcode.

These are logical owner transitions, not demonstrated OS thread switches. Frame
creation and GC are separate possible costs. The source path and counts establish
excessive granularity as a concrete candidate; frequency does not establish its
CPU fraction. The old phase label must not justify arithmetic-only JIT work.

## Mature mechanisms and applicability

[V8 Sparkplug](https://v8.dev/blog/sparkplug) emits direct code over resolved
bytecode, keeps compatible frames and calls shared builtins from compiled code.
Its relevant distinction is execution versus builtin semantics: reusing a builtin
does not require returning to an outer scheduler for every synchronous operation.
It trades code generation/port maintenance for reduced decoding and dispatch.
VJ can use the shared-frame/shared-semantics mechanism without importing JavaScript
object or GC rules. V8's reported benchmark gains are not a prediction for VJ.

[LuaJIT's ARM64 VM](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/vm_arm64.dasc)
keeps successful table reads in its execution loop and branches to a semantic
helper when type, lookup or metamethod behavior requires it. Even that helper can
complete a read and resume execution; source metamethod invocation is a distinct
transition. The applicable principle is separating ordinary data access from
user-code effects. VJ must retain its own nominal types, initialization, reference
authority, array bounds and task lifecycle, rather than copy Lua's representations.

| Candidate | Cost addressed | Decision |
| --- | --- | --- |
| More arithmetic lowering or architecture ports | Remaining scalar decoding on those paths | Defer as the primary performance action; current full-workload gain is small |
| Pool frames or scratch objects | Managed call/return allocation | Investigate only after its allocation/CPU cost is isolated; does not remove thousands of synchronous stops |
| Shared synchronous operations within one canonical borrow | Repeated kernel/activation/completion transitions and invariant checks | Preferred next investigation and implementation contract |
| Move every Host operation into generated execution | All Host handoffs | Reject: IO, suspension, source callbacks, shared state and allocation/GC have different contracts |

## Ownership and operation effects

Build immutable operation plans from admitted core opcodes and authoritative Host
contracts. User annotations cannot assert that an effectful operation is pure.
Each plan records input/result shapes and offsets plus whether it can allocate,
collect, suspend, invoke source code, access shared state or perform external effects.
Unknown operations retain a conservative boundary until their owner contract is
established; an app/function name is never an execution-policy selector.

The session binds one operation environment to its exact checked program, heap,
reference owner, literal pool and root domain. The activation authenticates that
binding and its registered token once when entering a physical execution borrow.
Plans and executable storage remain pinned. No pointer/span/helper context escapes
the borrow. No second boxed frame, legacy continuation translation or per-instruction
value transaction is introduced.

A common synchronous operation implementation serves the reference executor and
the native emitter. It consumes initialized canonical inputs and commits a complete
result. Admission resolves immutable representation/type facts. Dynamic array
bounds, discriminators, concrete resources, foreign publication and actual callable
identity checks remain where runtime data can invalidate them. Removing repeated
owner checks is permitted only inside the already authenticated noncollecting,
serialized borrow; public and foreign entry checks remain required.

Initial literal, inline record and tagged operations have no source callback,
suspension or external effect. Allocation-free String/array operations require an
explicit audit of their implementations. Allocating operations require the collection
protocol below. A pure classification must not hide native allocation, mutation,
resource teardown or error behavior.

## Failure, collection and execution exits

Helpers cannot unwind C++ exceptions through generated frames. Preserve an explicit
success, semantic rejection, exception or collection-needed outcome. A failed
operation leaves its destination and instruction cursor uncommitted. After an
exception, release the physical borrow before propagating the original exception.
Keep simultaneous phi staging and checked multiword/zero-width representation.

An allocating helper must detect collection/capacity needs before publishing any
partial result. It may not collect inside the borrow. It publishes the exact
instruction/root-map position and returns to the collection owner. Retrying after
collection cannot debit the language instruction twice, repeat an external effect,
or loop indefinitely when live data still exhausts capacity. Specify the terminal
capacity failure and retry limit before implementation. Nonallocating runs retain
bounded instruction budgets and cancellation/scheduling opportunities; changing
collection cadence requires checking resource-release and language observations.

External IO, shared-state protocols, source callbacks, suspension and managed-call
lifecycle continue through their semantic owners. Replace native handoff through
reference execution with explicit typed effect/return exits: the native execution
owner consumes the instruction exactly once and publishes its canonical state;
the activation establishes the pending/returned state directly. There is no permanent
adapter that reinterprets the boundary opcode. Keep dynamic call selection and
reference validation at their owning boundaries.

## Replacement order and acceptance

1. Audit authoritative operation effects and isolate state handling from builtin
   computation/publication. Record which concrete methods can allocate, collect,
   call user code, mutate shared data or produce external effects.
2. Define the common synchronous operation/typed exit contract and its exact
   program/root/frame authority. Preserve failure-before-commit and exception
   retirement. Replace the old completion coupling instead of adding another
   application-specific fast path.
3. Replace the kernel-mediated synchronous owner with the common implementation;
   make the reference executor and machine emitter consume it. Preserve the same
   semantic implementation for every admitted program.
4. Verify all quantum/phi/branch states, multiword/zero-width values, Bool/Float bits,
   dynamic indices/tags, foreign and stale references, OOM, collection/retry, code
   retirement, nested calls, captures, globals, cancellation and resource cleanup.
   Keep CMake sanitizer and ordinary CLI evidence separate.
5. Run ordinary source/artifact/Node qualification and independent replay of the
   fixed application. Report all absolute values/ranges/ratios, startup compilation,
   code RSS and the remaining gates. Measure reduced owner transitions separately
   from CPU improvement; one does not prove the other.

Expected direction: reduce per-response CPU and synchronous execution transitions.
The numerical benefit is unknown. Code size, helper calls, collection policy and
startup admission can offset it. If equivalent performance does not improve, revise
the causal claim and profile the remaining common owner rather than stacking local
optimizations. This belongs in core execution infrastructure for backend/automation
work; one operation contract improves agent inspection and repair while adding an
explicit effects/collection boundary that requires careful maintenance.

## Initial operation audit and replacement slice

The initial common execution interface admits pooled literal loads, all inline
record operations except canonical copy (already native), variant/optional
operations, nonallocating array read/length operations and nonallocating String
operations. Aggregate output/argument scratch is bounded and reserved at session
admission. These methods do not collect, suspend, call source code or perform
external effects; semantic rejection and native exceptions still propagate.

Array construction/update/append and `ComponentString::allocates` operations keep
the existing allocation/capacity/collection boundary. IO, Task creation, shared
cells, globals and user calls retain their effect owners. This is a component
replacement step, not a revised goal or a claim that all synchronous transitions
have been removed. Allocating-helper retries are not introduced in this slice.

The common interface is constructed only by the session owner and binds exact
program, reference and root identity. Activation entry authenticates it before
borrowing. A private-constructor frame capability exposes checked read/publication
inside that borrow, sharing the existing failure-before-commit implementation.
Native helper status distinguishes absent/unsupported operations from semantic
failure and captured exception; unsupported operations refund the attempt's
instruction debit and preserve their cursor before the existing effect boundary.
No output or instruction cursor is committed on failure. Reference execution calls
the same computation/publication owner directly with C++ RAII; generated execution
uses a no-unwind callback. Both consume one instruction on success.

The existing aggregate and String boundary APIs become wrappers over the common
computation, rather than a second semantic implementation. All root/child/callback
activation routes receive the same retained operation owner. The remaining native
effect handoff through reference execution is explicitly scheduled for typed-exit
replacement; it is not a permanent compatibility adapter. Required gates compare
reference/native/common-owner quantum behavior, multiword/tag/reference failure,
OOM/borrow retirement, runtime owner mismatch, GC and the full equivalent product.

## Implemented slice and measured intervention

The session-owned operation binding is retained by root/initializer, synchronous
and asynchronous children and request callbacks. Native and reference execution
invoke the same aggregate/String computation and checked publication inside the
canonical borrow. Module and ordinal jointly identify a Host operation; a new
actual-session gate exercises the Variant.Is/String.Equal ordinal collision.
Foreign runtime bindings are rejected before execution. Allocating operations keep
the prior capacity/collection contract and do not collect inside the borrow.

Eleven normal and eleven independent CMake ASan/UBSan targets, fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. These are
scoped gates, not full language or sanitized root CLI acceptance.

Three uninstrumented 15-second rounds per ordinary source/artifact/Node lane keep
the same application, input and response contract. Source CPU changes from
0.380886 (0.379631–0.388482) to 0.285365 (0.285226–0.290638) ms/valid response;
Node is 0.028476 (0.028445–0.028553). CPU falls 25.08%, throughput rises 33.57%,
p95 falls 24.50% and RSS rises 1.52%. Source CPU still fails the 2× gate at 10.02×
Node. Startup ranges overlap and no startup improvement is established.

Separate paired diagnostics show approximately 418.36 activation advances per
response, down from 3146.94 (86.71%). Diagnostic CPU perturbation is 0.43–0.81%;
scores are excluded. Moved phase scopes disappearing is not omitted workload:
those operations execute inside advance. Counts include startup/qualification,
inclusive times overlap, and no exclusive CPU share or complete cause is proven.
The evidence confirms a material ownership-granularity cost. Residual managed
calls/returns and allocating boundaries require fresh attribution; typed effect
exits and allocating-helper collection protocols remain open.

See the [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md),
[paired performance](../plan/evidence/component-synchronous-owner-performance-stage-1791590233868957000/derived-comparison.json) (unavailable)
and [paired diagnosis](../plan/evidence/component-synchronous-owner-phase-diagnostic-1791590416177123000/attribution-comparison.json) (unavailable).
