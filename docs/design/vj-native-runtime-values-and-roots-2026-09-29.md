# Native Runtime Values and Root Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status (updated 2026-09-29): The Rust owner-scoped generational value table is integrated into `ExecutionState`. The collector traces handles stored in parked native continuations and in scoped native-helper roots, following nested closure/cell references. Task handles now carry the task-arena identity in `VjValue.auxiliary` and the slot/generation in `payload`; decoding rejects a handle from another interpreter instead of silently rebinding it to the receiver's arena. Focused tests cover active task-handle roots, cross-interpreter rejection, stale-handle rejection, and reclamation after releasing a root. The host-call thunk snapshots its ABI arguments, activation frame, and a nested stack-linked root-frame chain for the duration of the helper call; heap handles and task handles are published to their respective collectors, and generated handles receive the corresponding current arena identity. The reader validates counts, reserved fields, and depth. Typed-CFG safepoint liveness drives generated stack-linked root records around supported synchronous calls and source-string allocation helpers; native function return/error/suspend exits unlink their records. Immutable source string literals lower through owner-scoped handles and pass through typed host-call arguments; focused coverage exercises literal lowering, handle transfer, and host decoding. The shared closure allocator is not yet called by generated `MakeClosure` instructions; dynamic closure invocation, arbitrary dynamic results, and generated-code survival across forced collection remain unimplemented or unproven. Ordinary `vj run vjblog/api.vj` still fails compilation at `middlewarei (unavailable retained target: `composed`)`, which requires array-held captured async closures. Variant A remains incomplete and is not benchmark-eligible.

## Problem

The native baseline currently lowers scalar CFG values and a restricted set of
direct and host calls. The representative application also needs arrays,
strings, objects, closures, dynamic calls, module initialization, and async
continuations. Adding a special path for `middlewarei (unavailable retained target: `composed`)` would not
solve those shared requirements. Generated code also cannot expose Rust enum
or heap layouts, retain raw Rust pointers, or hide live managed references from
collection.

## Verified Native Lowering Blocker

The checked CFG permits `Call` to consume any checked function-valued `CfgValue`.
The native compiler now propagates declaration identities through local
stores, loads, and same-target phis, allowing one proven target to use a direct
native call. Mutable locals with multiple statically known targets now lower
to function-ID comparisons and native branches for synchronous,
non-capturing Int/Bool targets with matching signatures. This is not general
dynamic callable support: it still cannot dispatch indexed callables, closures,
or runtime-sourced function values. In particular, `std.httpRouter` stores `Middleware`
values in an array, retrieves one by index, and calls it; the ordinary VJBlog
route gate therefore still fails before serving. `MakeClosure`, aggregates,
and other non-scalar results also fail native result-type checks. These are
representation and call-ABI gaps, not a missing optimization pass.

Adding an indexed-call case alone would leave local callables, merged callable
values, closures, aggregate arguments, and results unsupported. The baseline
needs one value-lowering contract that covers every checked `CfgValue`:

| Design | Benefit | Cost or rejection reason |
| --- | --- | --- |
| Keep primitive values in typed Cranelift registers; represent managed values and closures as session-owned generational handles, and represent function declarations as checked function IDs; assemble the fixed-width `VjValue` only at helper and continuation boundaries | Preserves scalar lowering while giving arrays, objects, closures, and function values one checked representation | Requires type-directed CFG values, explicit helper ABIs, generated liveness roots, and native wrappers for dynamic calls |
| Store every CFG value as a full `VjValue` | Uniform compiler and GC representation | Adds tag/auxiliary handling and memory traffic to every scalar operation; no evidence yet that the simpler lowering compensates for the hot-path cost |
| Add a special lowering for indexed middleware calls | Could remove the first observed compiler error | Rejected: leaves the general checked-CFG call contract unsupported and creates a workload-specific branch |

The first design is the implementation direction because the checked CFG
already carries static types and liveness. The broad-route CPU profile
attributes cost across generic frame dispatch, dynamic function/closure calls,
task settlement, host services, and value allocation/lifetime; it does not
support treating scalar arithmetic as the complete bottleneck. This keeps
statically known numeric values unboxed and gives every non-scalar value an
explicit checked representation. A dynamic call must resolve a function ID or
closure handle to a generated native entry through a uniform wrapper; it may
not dispatch the body through the interpreter. Captures are explicit arguments
in that wrapper contract.

## Callable Representation Research

Go's internal ABI represents a function value as a pointer to a closure object
whose first word is the entry program counter and whose remaining storage holds
the closed-over environment. Closure calls use the ordinary function calling
convention plus a context pointer. This makes non-capturing and capturing calls
share one call model, at the cost of an indirect code target and environment
access. See the [Go internal ABI closure section](https://go.dev/src/cmd/compile/abi-internal#Closures).

Rust keeps plain `fn` pointers distinct from capturing closures. A function
pointer names code and has a concrete signature; closures implement `Fn`,
`FnMut`, or `FnOnce` according to their capture and call behavior. A trait
object provides late binding through a data pointer and vtable, adding an
indirect lookup and requiring an object lifetime. This prevents a raw code
pointer from being mistaken for a complete capturing callable. See the
[Rust function pointer documentation](https://doc.rust-lang.org/beta/core/primitive.fn.html),
[`Fn` documentation](https://doc.rust-lang.org/core/ops/trait.Fn.html), and
[trait object representation](https://doc.rust-lang.org/reference/types/trait-object.html).

Swift SIL separates function references from closure formation: `function_ref`
names code, while `partial_apply` forms a callable with captured context.
Lowered function types preserve calling convention and argument layout. See
the [Swift SIL reference](https://github.com/swiftlang/swift/blob/main/docs/SIL/SIL.md)
and [ABI stability manifesto](https://github.com/swiftlang/swift/blob/main/docs/ABIStabilityManifesto.md).

For VJ, retain direct native calls when the compiler proves one declaration.
Represent a dynamic callable as a checked code identity plus an optional
session-owned environment handle; keep host callables in a separate tagged
identity. The call site supplies its checked signature, and a generated native
wrapper resolves the identity and passes the environment explicitly. This
borrows Go and Swift's code-plus-context model while preserving Rust's
distinction between code-only functions and captured closures. It avoids raw
executable pointers in language values and lets the session validate code and
environment ownership. Dynamic dispatch, environment access, wrappers, and
root publication have costs; direct calls must remain direct, and no backend
may call an unsupported body through the interpreter. This is the proposed
general contract; wrapper dispatch and dynamic value slots are not implemented.

The first higher-order slice now carries checked function identities through
direct call arguments into function-typed parameters. The backend propagates
parameter target sets across the entry-reachable synchronous call graph, then
emits a direct call for one target or checked function-ID branch dispatch for
multiple targets. Unreachable callers cannot add candidates or force unrelated
functions into the native compilation set. Ordinary CLI tests cover both call
forms and unreachable-caller exclusion. This still does not provide runtime callable
representation: targets originating in arrays, globals, closures, or host
helpers remain unresolved. The next slice must propagate identities through
native-visible arrays, then generalize to checked callable values with captures
and managed arguments/results.
Each slice must use the same value and root contracts, pass the product
semantics tests, and leave the ordinary VJBlog route gate as the acceptance
test. This ordering grows general mechanisms; it does not declare partial
coverage to be application parity.

## Design

Keep the fixed-width `VjValue` ABI as the only value exchanged between
generated code and runtime helpers. Immediate scalar tags carry bits directly.
Function IDs, host-function IDs, and task IDs carry checked owner-local
identities. A runtime-value handle refers to a slot in a `NativeValueStore`
owned by the active execution session. The slot stores an ordinary Rust
`RuntimeValue`; it does not expose its representation to generated code.

The runtime-value handle uses the ABI's `auxiliary` field for the
`NativeValueStore` arena identity and packs generation and slot into `payload`.
The helper validates tag, arena, slot bounds, slot occupancy, and generation
before reading or moving a value. Slots are non-moving; reuse increments the
generation. A stale or foreign handle is a structured runtime error. Handle
identity is valid only in the session that created it and must never be
serialized as a program value.

Task handles use the same ownership rule: `auxiliary` carries the unique
32-bit `TaskArena` identity, while `payload` packs the task slot and its
generation. This keeps the complete task identity inside the fixed-width ABI
and prevents two sessions with the same slot and generation from accepting one
another's handles. The arena identity is process-unique and allocation fails
closed if the 32-bit identity space is exhausted.

Each native activation must own the handles it creates or receives. Its root
map is to be derived from checked CFG liveness and include live SSA values,
live local slots, call arguments, and continuation spills. A helper that can
allocate or invoke VJ code is a safepoint: generated code must publish the
activation's live root map before entering it. The execution owner already
traces handles found in parked continuation slots and follows their ordinary
managed-heap references. At the host-call helper boundary, the runtime also
registers a scoped snapshot of ABI arguments and the current `VjNativeFrame`
slots; the root scope is removed after the helper returns, including errors.
This does not expose live registers or locals from a synchronous native CFG
function, and generated code does not yet populate dynamic continuation
slots. It therefore does not establish general native-frame safety. Once
implemented, inactive/dead activation slots are released at their proven last
use, and parked async activations retain roots until resume or cancellation.

Closures and shared cells continue to use the managed heap's stable `HeapId`
identity internally. A runtime-value handle can root a `RuntimeValue::Closure`
or `RuntimeValue::Cell`; the collector visits that heap ID and recursively
traces captures. Generated code only sees the session-scoped ABI handle. This
keeps `ManagedHeap` non-moving and avoids encoding Rust pointers or private
heap layout in JIT code.

Static calls to known declarations may lower directly to native entries.
Dynamic function and closure calls use the checked callable identity, the
call-site signature, and the session's compiled function table to reach a
generated native entry. The exact direct-indirect ABI remains open for
measurement, but it must pass the closure environment explicitly and must not
silently execute the callee through the interpreter. Host calls use the
existing checked host ABI. Runtime helpers implement generic operations for
values whose representation is dynamic; helpers may not become per-operation
interpreter fallback.

## Ownership and lifetime

- One `NativeValueStore` belongs to one `ExecutionSession` and is accessed only
  on that session's execution-owner thread.
- An activation owns all non-immediate handles in its root map. Copying an ABI
  record does not duplicate ownership; CFG liveness decides the one live root
  for each value identity.
- Before a safepoint, every live handle is published in the activation root
  map. Values returned by a helper enter a temporary result root until the
  generated caller installs them into a live CFG slot.
- On suspension, only liveness-proven values and locals are copied to the
  parked activation. Their roots remain registered while unrelated sessions
  continue running.
- On return, error, cancellation, or failed compilation, activation-owned
  handles are released exactly once. Failed compilation publishes no entry
  and performs no module initializer side effect.
- Native code and root-map metadata live at least as long as every active or
  parked activation that refers to them.

## Concurrency and failure modes

The first implementation remains single-owner and non-concurrent within one
execution session, matching the existing scheduler and managed heap. Independent
sessions may run on independent threads because their handle arenas, task
owners, and code modules are distinct. The ABI rejects stale, foreign, mistagged,
or type-incompatible handles. Missing roots are an implementation defect and
must be caught by forced-collection tests at every helper safepoint. Unsupported
reachable CFG operations remain compile errors; no operation falls back to B.

## Migration sequence

1. Add the owner-scoped generational runtime-value table and ABI encode/decode
   operations. Test stale, foreign, invalid, and reused handles. (Implemented.)
2. Encode checked function and host-function identities in the fixed-width ABI
   and propagate identities through local stores, loads, and same-target phis.
   (Implemented; product tests cover local storage and a same-target merge.)
3. Propagate known function values into function-typed parameters at direct
   reachable call sites, then dispatch among multiple function IDs stored in mutable
   locals. (Implemented for synchronous, non-capturing functions with supported
   signatures; ordinary CLI regressions cover parameter flow and two targets.)
4. Define a general checked callable descriptor and support values loaded from
   arrays, globals, closures, or runtime helpers. (Not implemented.)
5. Extend the current helper-argument/frame snapshot into compiler-generated
   activation root maps from CFG liveness. Publish live roots at every native
   helper safepoint. Force collection at synchronous and parked helper
   boundaries; verify active values survive and dead values are reclaimed.
6. Lower general value loads, construction, indexing, field access, and
   mutation through typed runtime helpers. Preserve checked types and spans.
7. Compile closure bodies reachable from the entry and implement dynamic calls
   through the compiled-function table. Test closure captures, returned
   closures, nested calls, thrown errors, and async suspension/resumption.
7. Add module initialization and global ownership, then run the full engine
   semantic suite and the ordinary VJBlog route response contract.
8. Only after all reachable application operations use A or explicit runtime
   helpers, collect uninstrumented paired startup and throughput results. Keep
   cold source and warm artifact results separate.

## Acceptance

The ABI unit tests prove layout and handle validation, not application parity.
The collector gate requires live/dead roots, nested closure captures, task
parking, cancellation, and forced collection during host/helper calls. The
product gate requires the complete static-check-before-effects contract and
all fixed public-route response/body/header checks through ordinary
`vj run vjblog/api.vj`, with A's build identity verified. A receives no
performance score before those gates pass. Its measurements use the same
16-route fixture, Node version, pair order, response contract, and process
accounting as B. CPU, throughput, p95, startup, and memory are reported
separately with raw evidence.
