# VJ Runtime Value and Trust-Boundary Redesign

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** architecture proposal; first-class VM-managed Map/Set is the selected target for the typed-collection lifecycle defect, while the complete value/embedding redesign and API migration remain open. The NaN/tag classification correction is implemented in core VM/native boxing and generated-code boundaries. No performance gain is claimed.
**Scope:** VM values, native-tier values, GC identity, and host/public API ingress.
**Decision question:** how can ordinary interpreter/JIT value classification avoid global membership lookups while preserving rejection of forged, stale, foreign-VM, and native-owned references?

**Performance evidence refresh (2026-09-26):** A current ReleaseFast sample
again records `registered_object_contains` and recursive-mutex slow paths on
the ordinary request owner thread. Two current VM snapshots recorded 4,402
and 4,612 collections but only 3.55 and 4.36 seconds of cumulative GC elapsed
time; a newer profile did not reproduce an older high-GC attribution. This
raises the priority of the trusted-value boundary while leaving its causal
contribution to the full Node gap unproven. See the
[current request-path root-cause checkpoint](vj-startup-and-request-performance-root-cause-2026-09-25.md)
for run identities, limits, and the required counterfactual.

## Current trust-boundary inventory

`VjValue` currently serves three roles with one representation:

1. VM-internal tagged values in bytecode execution, stacks, globals, fields,
   and async task state.
2. Public C API inputs and outputs, where the caller may construct or retain
   raw bits independently of the VM.
3. Native-runtime values, where the linked native backend has its own boxed
   object and dynamic-handle registries.

Those roles do not have identical trust or lifetime guarantees. The VM value
helpers are also asymmetric: strings, arrays, functions, and closures can be
classified from tag bits; generic objects call the process-wide managed-object
registry; boxed 64-bit integers use the same registry. The generic object tag
must cover several runtime-managed types, so the tag alone does not prove
pointer provenance or concrete subtype. `registered_object_contains()` locks
`g_gc_registry_mutex`, checks the VM heap-page index, and may search the
fallback registry. That provides process-wide membership validation, but does
not by itself prove that a registered value belongs to the VM currently using
it.

### Boundary matrix

| Boundary | Current API/source evidence | Required contract before internal checks change |
|---|---|---|
| Host to VM storage | `vj_vm_define_global`, `vj_vm_set_global`, and `vj_vm_push` accept raw `VjValue`; their implementations store/push the bits without a shared decode/owner-validation step. A successful `vj_vm_push` then removes one matching returned-value root. `vj_stack_push` and public array/collection setters are additional value-bearing surfaces. | Validate canonical encoding, liveness, VM ownership, and any required retained-root lifetime before admitting a host value to VM-owned storage. Reject without partial mutation. |
| Host to VM call | `vj_vm_call_value` accepts a raw callee and argument array; `vj_vm_call` forwards arguments through that call path. `vj_vm_task_submit_opts` copies value words into a task record and installs managed roots. | Decode the complete argument set before effects begin. The admitted values remain rooted for the entire synchronous call or task lifetime, including cancellation and failure. |
| VM to host result | Managed results from `vj_vm_call_value` (and thus `vj_vm_call`) get an entry in `returned_roots`; `vj_vm_release_returned_value` removes the first matching raw-bit entry. `vj_vm_get_global` only copies from a global cell, so the global remains a root while unchanged, but no host lease protects a value after replacement/removal. `vj_vm_pop` removes the stack root and `vj_vm_peek` returns a raw copy without adding a host root. | Every managed value returned to a host must have an explicit borrowed-scope or retained-handle lifetime and one deterministic release operation. Copying the 64-bit value must not silently extend or invalidate its lifetime. |
| Native callback ingress/egress | Registered native callbacks receive VM values and may return a `VjValue`; native extension code can also call public predicates and value constructors. | Define callback arguments as owner-scoped borrowed values and validate callback results once before they re-enter VM state. A callback must not retain a borrowed value beyond its scope without acquiring a persistent handle. |
| VM-internal execution | `vj_is_obj`, `vj_is_object`, and boxed `vj_is_int` are used across VM, stdlib, baseline, and Mid-tier implementation files. Their generic-object paths can reach the global registry for values already held in VM-owned storage. | Internal code receives a distinct trusted value type or an unforgeable admitted-value scope. Internal classification must not accept arbitrary public bits, and GC liveness/owner invariants must be maintained across every store, safepoint, and suspension. |
| Native backend | `src/runtime/vj_native_runtime.cpp` has a separate `vj_is_obj`, boxed-object registry, request-local handles, and native dynamic-handle path. | Keep native-host and VM-managed representations distinct. Do not redirect one backend through the other's registry or assume the ordinary `vj-server` profile measures native-backend costs. |

This inventory disproves the shortcut “change `vj_is_obj` to trust the object
tag.” The public API exposes raw `VjValue` construction and raw-bit ingress,
and VM heap membership alone does not establish per-VM ownership. It also
shows why a single global predicate has become overloaded: it is used both as
a public malformed-value guard and as an internal type test. Those operations
need different contracts and must be split at the architecture boundary.

## Proposed representation and lifecycle contract

The redesign target is checked public handles and a trusted internal value,
with no per-predicate global lookup inside VM execution:

1. Reserve raw tagged `VjValue` for VM-internal use and remove it from the
   supported embedding contract. The current public 64-bit envelope cannot
   express owner, borrow scope, or an independently releasable root. Treat
   every incoming legacy word as untrusted; constructor history does not
   prove pointer lifetime or VM ownership.
2. Introduce a source-private `VmValue` type for values admitted to a specific
   VM. Conversion is permitted only inside a checked owner execution scope.
   Its invariant is: every generic object payload is live, precisely rooted
   when required, and owned by that VM; immediate values are canonical; native
   resources are represented by their own capability type.
3. Decode at public ingress, before any VM read or mutation. For a managed
   value, validate the registry membership before dereferencing its header,
   validate the exact type and owning VM, and acquire a scope root or retained
   handle as required. The check must distinguish stale, forged, and foreign-
   VM values and return a typed boundary failure. Do not turn a failed check
   into `null`, a no-op, or another valid value.
4. Encode at public egress. A result either borrows a host-call scope whose
   lifetime is explicitly bounded, or owns a per-VM retained handle with a
   generation and deterministic release. Existing call-result release
   semantics and APIs that currently return raw values must be reconciled
   before any external value can outlive its VM root.
5. Inside VM execution, the interpreter, baseline tier, Mid-tier, standard
   library, Promise continuations, and GC roots use `VmValue` and owner-local
   type predicates. Debug validation may assert the invariant at selected
   boundaries, but production hot predicates do not reacquire the global
   membership mutex.
6. Native callbacks receive borrowed `VmValue` views valid for that callback
   only. Returning a host value crosses the decode boundary. Background workers
   receive no `VmValue`, GC pointer, or VM frame; they exchange immutable
   scalar records and retained opaque VM capabilities through the owner queue.

Public `VjValue` must not be changed into a context-free slot token to preserve
its current 64-bit size. Public helpers such as `vj_is_obj(VjValue)` lack a VM
argument and raw copies do not carry an independently retainable generation.
The supported embedding API therefore uses explicit owner scopes and
persistent handles; raw tagged bits are private implementation data. A
process-global slot table is rejected because it would move the shared lookup
to another data structure.

### Resolved public value-boundary design

The source audit closes the design choice between three possible models:

| Model | Benefit | Failure/cost | Decision |
|---|---|---|---|
| Keep raw `VjValue` at the public API and validate each operation | Smallest source and ABI diff. | Does not express borrow/retain lifetime; makes every API independently reproduce provenance rules; leaves internal callers paying a shared validation path unless a second trusted path is added. A root installed after callback entry is too late if the callback collects. | Reject as the embedding model. Raw values remain private VM implementation data only. |
| Encode every managed value as a process-global handle | Copyable token and easy generic predicates. | Moves the shared lookup into a global table; needs synchronization, generation management, VM ownership checks, shutdown tombstones, and still charges internal operations if used there. | Reject. No process-global handle registry. |
| Owner-local scopes plus explicit persistent handles | Scope slots are already roots; internal values stay compact and bypass host bookkeeping. Persistent escape is explicit and owner-bound. | Host crossings require a live scope; slot growth and root scanning consume memory; persistent handles need release accounting and shutdown invalidation. The C embedding ABI must change. | Adopt as the public embedding model. |

The next embedding ABI separates three value domains:

1. `VmValue` is a private compact runtime value used by bytecode execution,
   compiler tiers, globals, fields, GC, feedback, and task continuations. It
   is never constructed from raw host bits. Only owner-thread VM transitions
   may create it from a checked host handle.
2. `VjLocalValue` is an opaque slot plus scope epoch. Every API that consumes
   it also receives the active `VjValueScope`; the scope belongs to one VM and
   owns the root slots. A local is rejected if its scope is closed, belongs to
   another VM, or its slot generation is stale. Scope close invalidates all
   locals and releases those roots together. Scalar constructors may remain
   immediate typed values where they carry no managed pointer; conversion to
   a managed runtime value still occurs through the explicit scope.
3. `VjPersistentValue` is an explicit retained capability backed by a
   generation-checked slot in that VM's handle table. Retain copies a scoped
   local into the persistent root table; release invalidates that generation.
   It retains a small context control block so release after VM shutdown is
   safe, while the VM heap itself is not kept alive by a stale copied token.
   Cross-thread release is queued to the owner while the context is active.

Public native callbacks receive a callback-local `VjValueScope` and
`VjLocalValue` arguments. Runtime-owned native functions use a separate
private callback signature over `VmValue`; they do not pay public handle
conversion. Results, exceptions, debugger values, collection reads, and task
error payloads use the same local/persistent distinction. Boundary failures
distinguish stale scope, stale generation, wrong VM, wrong owner thread,
closed runtime, and allocation failure; no invalid value is replaced by null
or silently ignored.

This requires a deliberate embedding ABI major-version change. The old raw
functions are not retained as exported compatibility wrappers: while callers
are migrated, the repository may have compile-time transitional work, but the
completed supported ABI has only checked handle entry points. Internal
runtime use moves to typed private signatures before registry membership
checks are removed. This avoids both a permanent unchecked escape hatch and a
second slow public path in hot VM code.

The design is falsifiable. Scope tests must show values survive forced GC
until scope close and become invalid afterward; persistent values survive
scope close, are independently releasable, reject stale generations and
cross-VM use, and do not keep the runtime heap alive after shutdown. The
ordinary interpreter, baseline, and optimized paths must receive identical
`VmValue` semantics. A paired ordinary-path benchmark must then show registry
membership removed from internal classification without changing valid
responses, error behavior, or GC reachability; this is a target, not a result.

### Migration and acceptance order

1. Create a complete public value API inventory: every function that accepts,
   stores, returns, formats, compares, roots, or releases `VjValue`, including
   `vj_array_*`, stack/collection/channel APIs, debugger entry points, task
   submission, and exception values. Classify each as ingress, egress, or
   internal-only; identify functions whose signatures cannot express a safe
   lifetime today.
2. Define one boundary codec and owner-scope contract, including stale-pointer
   handling, cross-VM rejection, scope-root transfer, persistent release,
   callback failure, shutdown, and all failure results. Resolve the
   `vj_vm_get_global`/stack/array return lifetime contract explicitly.
3. Convert VM-private storage and execution helpers to `VmValue`; keep C ABI
   adapters responsible for decode/encode. Do not retain a second unchecked
   implementation path behind aliases or a feature flag.
4. Add positive and negative tests for canonical primitives, each managed
   object family, forged tags/payloads, stale values, cross-VM values, nested
   host calls, callback returns, GC during borrowed and retained lifetimes,
   cancellation, and shutdown. Test public API behavior separately from
   internal VM predicates.
5. Prove parity between interpreter, baseline, and Mid-tier execution, then
   run an ordinary default `vj run` mixed-workload A/B with identical fixture,
   selector, full response validation, and graceful shutdown. Report registry
   lookup cost, owner CPU, process CPU per response, throughput, latency, and
   RSS. Keep source-cold and image-restored startup comparisons separate.

No representation change is authorized by the current profile alone. This
document now supplies the design boundary and falsifiable acceptance contract;
implementation begins only after the API inventory and codec failure/lifetime
semantics are complete.

## Executive decision

Adopt one internal value representation and distinct host lifetime domains:

1. **Internal `VmValue`:** a source-private runtime-owned tagged value used by the interpreter, baseline/JIT code, VM stacks, globals, managed object fields, GC roots, runtime feedback, and async continuation state. It is a distinct type from public `VjValue`, with no implicit raw-word constructor. Its tag identifies the value family without consulting a process-global registry. Managed payload pointers are dereferenced only where the owning VM/runtime invariant proves liveness.
2. **Embedding-local values:** opaque scope-bound slots rooted by the VM for one host/native callback or embedding operation. Primitives may be immediate; managed references live in root slots. Slot validity is bound to VM + scope epoch and cannot be reconstructed from arbitrary bits.
3. **Embedding-persistent values:** explicit retained handles for values that must outlive one scope. Store them in a per-VM slot table with generation and owner metadata; release deterministically. Cross-thread releases must be transferred to the VM owner, not mutate owner-local GC state.
4. **Native resources/capabilities:** separate typed handles with their own ownership, cancellation, and close contracts; never encode them as managed object pointers.
5. **VM execution ownership:** each VM has one owner thread from heap/bootstrap initialization through asynchronous settlement and final teardown. VM values and heap state are accessed only on that thread. Other threads submit immutable work records and return opaque handles through the owner queue; they do not enter the VM by swapping thread-local context. Creation must establish the owner context before registering standard-library objects, and destruction must keep it valid until all owner-side callbacks and roots are drained.

This refines the earlier single-external-handle proposal using the mature embedding patterns: V8 separates scope-local `Local` from retained `Persistent` handles, while Lua uses stack-indexed values for call-local exchange and registry references for persistence ([V8 handle guide](https://chromium.googlesource.com/v8/v8/+/refs/heads/lkgr/docs/heap/handles.md), [Lua 5.4 C API](https://www.lua.org/manual/5.4/manual.html#4.1), [Lua registry](https://www.lua.org/manual/5.4/manual.html#4.3)). For VJ this keeps the common embedding callback path scoped and rooted, and reserves generation-table lookup for actual persistence. Handles exist at host crossings; interpreter/JIT/stdlib hot paths pass `VmValue` directly. The embedding ABI changes so no exported compatibility call continues accepting unchecked raw `VjValue` words.

### Runtime feedback and value-boundary composition

The two runtime proposals address different costs and must share one value
contract. `VmValue` is the representation used by feedback recorders to
classify VM-produced operands and receivers. A `FeedbackSiteId` is the stable
function-local coordinate used to select mutable feedback state. Neither
substitutes for the other: direct-indexing a feedback slot does not make an
arbitrary `VjValue` safe to dereference, and trusted value tags do not remove
the per-event bytecode-offset hash lookup.

The live feedback profile also stores observed function/closure targets as
managed pointers and exposes them to the GC root visitor. Those references
must remain owner-rooted while the mutable profile is live; background tier
compilation receives an immutable snapshot with a separately proven module and
function lifetime. The site-index array itself contains only integers and is
not a GC root. A future sparse payload table must enumerate managed call-target
roots exactly once and preserve canonical bytecode offsets for diagnostics,
deoptimization, serialization, and invalidation.

The migration order is therefore: close raw `VjValue` ingress/egress and root
lifetimes; introduce the non-convertible internal `VmValue` through the VM,
GC, feedback, and native callback boundaries; then migrate feedback lookup to
compiler-assigned `FeedbackSiteId` with sparse payloads. Keep these as separate
change sets and counterfactuals so each has a clear correctness proof and
performance attribution. A site catalogue and its bytecode/image versioning
must be designed before changing recorder signatures; the VM-value boundary
must be proven before replacing checked predicates in those recorders.

This proposal deliberately does **not** choose a moving collector, a pointer cage, or the final public C++ class layout yet. Those are implementation choices below the lifetime contract. An additional NaN-box tag could separate wide integers from generic objects only as part of an encoding-budget change; there is no spare sign bit in the current numeric/tag discriminator. Even with a new tag layout, tagging alone cannot prove pointer validity, unify VM/native ownership, or remove all public-boundary checks.

The owner-thread rule is an architectural invariant, not a mutex optimization. V8 specifies that an isolate may be entered by only one thread at a time and provides `Locker` for synchronized thread handoff; Lua routes its API through an explicit state whose stack carries values across the host boundary ([V8 isolate contract](https://chromium.googlesource.com/v8/v8.git/+/HEAD/include/v8-isolate.h), [Lua C API](https://www.lua.org/manual/5.4/manual.html)). VJ chooses fixed owner-thread affinity rather than V8-style lock-and-handoff because its async runtime already resumes VM work on an owner loop. This removes lock handoff from the normal VM API path, at the cost that synchronous foreign-thread entry must become an explicit queued operation or be rejected. Worker threads remain available for blocking operations. The invariant gives each VM an unambiguous home for its heap, roots, feedback, and async registries. Unlike merely adding an owner-thread field, this rule is enforceable only if VM creation installs the owner before any managed allocation, every VM entry checks or queues foreign-thread work, and teardown runs to completion on the owner. The current source violates those preconditions, so the rule is a target contract and cannot be assumed by an implementation shortcut.

### Source-confirmed owner-context gap

The current owner context does not yet enforce the invariant above. In
`src/vm/vm_context.cpp`, `vj_vm_native_enter_impl(vm)` saves the current
thread-local VM and unconditionally assigns the supplied pointer. It does not
check the VM's owner or lifecycle state. `vj_vm_native_leave_impl` restores the
previous TLS pointer. The VM now owns one immutable thread identity, created
before managed bootstrap state and released after teardown. The task runtime
uses that same identity. This removes the former process-global owner map and
its duplicate task-runtime identity, but does not make unchecked VM entry safe.
The owner-identity change passed `zig build` and the focused
`zig build test-cpp20-runtime` suite. It is a lifecycle prerequisite, not a
measured request-path speedup or completion of the checked-entry contract.

Initialization order in `src/vm/vm.cpp` now establishes VM ownership before
stack, GC, and standard-library initialization. The five high-level execution
APIs, interpreter and tiered native calls, bootstrap registration, task/libuv
settlement, Promise reactions, and the application event-loop checkpoint now
use an owner-checked RAII scope. Native HTTP listener callbacks and a small
set of lower-level paths still use the unchecked private TLS setter.

These facts mean that the registry lookup cannot safely be removed on the
assumption that “the current VM is owner-thread confined.” That property is
not established by every current implementation path. The redesign makes
owner identity immutable in the VM context before the first owner-dependent
allocation and replaces many unchecked TLS swaps with a checked execution
scope. Each remaining external boundary must propagate admission failure
before reading or mutating VM state. Thread-safe control requests and worker
completions must use an owner queue; workers must not enter the VM by setting
TLS. Any remaining owner query on a hot internal path must use context-local
identity established by a live execution scope, not a process-global map.

The libuv realm contract is a separate, stronger layer and is already explicit:
each `UvRealm` owns its own `uv_loop_t` and captures an immutable owner thread;
`active_or_current_realm()` checks that owner, realm creation checks the VM
owner, and cleanup is owner-only. The `g_loop` token in
`src/stdlib/task_libuv.cpp` is a macro over the active realm's loop, not one
process-wide loop. The existing [libuv realm ownership contract](vj-libuv-realm-ownership-contract-2026-09-02.md)
already governs those transport/task semantics and should not be redesigned as
part of the value-boundary work. Its owner checks do not close the VM entry
gap: `vj_vm_run()` and `vj_vm_step()` read or mutate VM fields before entering
TLS, then call the unchecked enter function; neither first verifies the VM
owner. The design target is therefore a checked VM execution boundary that
composes with the established realm boundary, not a replacement event-loop
architecture.

### Public VM entry and teardown contract

The public VM API currently has no single owner-entry contract. The source
audit confirms these operation families and their required behavior:

| Operation family | Current source behavior | Required next-major contract |
|---|---|---|
| `vj_vm_run`, `vj_vm_step`, `vj_vm_call`, `vj_vm_call_value`, and `vj_vm_load_module` | These five APIs acquire a private RAII execution scope and return `VJ_RESULT_WRONG_THREAD` before reading execution state when admission fails; the others in the public VM API remain unaudited/unchecked. Interpreter, baseline, and mid-tier native dispatch plus the application/event-loop drain boundary also use checked scopes. | Extend owner/lifecycle admission to every stateful public API. Internal nested calls inherit the active owner scope; foreign-thread work uses an explicit owner queue. |
| `vj_vm_task_submit_opts` | Reads `vm->task_runtime` and constructs a Promise/Future before checking `vj_vm_task_is_owner_thread`; the wrong-thread path then rejects the Future. | At the public boundary, validate the VM capability and owner before reading VM/task state. If cross-thread submission is supported, enqueue an immutable request holding retained VM/value handles; otherwise reject before side effects with a typed error. |
| `vj_vm_destroy` | Returns `void`, ignores a failed `vj_task_uv_begin_shutdown_vm`, then proceeds through task, event-loop, and libuv teardown. The owner identity now remains valid until the end, but `vj_task_uv_cleanup_vm_impl` still returns without closing the realm when called off its owner thread. | Owner-only synchronous destruction returns an explicit result and preserves the live context on failure. A foreign thread may request shutdown through a retained VM capability; the owner drains callbacks, worker completions, roots, and realms before owner deregistration and memory release. |
| `vj_vm_native_enter` / `vj_vm_native_leave` | Removed from the public `vm.hpp` header and C-link wrapper. Task/libuv settlement and owner completion callbacks use a checked scope that preserves the current context when no owner VM exists; Promise reaction jobs use a checked scope that explicitly clears TLS for an ownerless host Promise. Native HTTP listener callbacks and a few teardown/dispatch paths still use private raw context primitives and need ownership/lifecycle review. A failed async admission rejects the associated Promise rather than running VJ code on the wrong thread. | Remove remaining unchecked product entry paths; retain only narrowly justified bootstrap/test primitives or replace them with explicit scoped capabilities. |

`VjResult` now has an additive wrong-thread value, used by the five high-level
synchronous execution APIs listed above. It has no closing-state value yet.
Void, pointer, and boolean APIs still cannot express the same failure
contract. The next-major ABI must use typed failures where callers currently
receive only `nullptr`, `false`, or no status. Do not overload
`VJ_RESULT_RUNTIME_ERROR` for an owner violation: callers need to distinguish
a rejected boundary operation from a language/runtime failure. Existing enum
values remain unchanged.

Owner identity is now attached to the VM lifetime. VM creation fails if its
mandatory owner context cannot be allocated; initialization failure paths
release that context, and successful teardown releases it last. The task
runtime consults the VM owner rather than storing another thread identity.
`UvRealm` still captures its own creating thread, and the raw VM entry points
remain unchecked. The current context stores only thread identity; it has no
generation, lifecycle state, or retained cross-thread capability yet.

The target is one mandatory `VmRuntimeContext` embedded in or unconditionally
owned by `VjVM`, initialized immediately after VM allocation and before heap,
stdlib, task, event-loop, or managed-value setup. It owns immutable owner
identity, a generation/lifetime identity, and the `initializing`/`running`/
`closing`/`drained`/`destroyed` state. The task runtime and libuv realm refer to
that identity; they do not independently choose a competing owner. Context
publication to other threads uses release/acquire ordering only after
initialization succeeds. Owner-only mutable VM state remains non-atomic and is
accessed only inside an admitted execution scope. Cross-thread shutdown/wakeup
uses a retained context capability and queue; it never changes the VM owner.

The destruction ordering is a source-confirmed lifecycle risk, not a reproduced
use-after-free claim. A wrong-thread destroy can fail to close the owner-affine
realm yet continue freeing VM-owned state because the current destroy entry
cannot return failure. No runtime reproduction is asserted here. Before
implementation, define whether synchronous destruction is strictly owner-only
and how a foreign shutdown request retains VM identity through completion; the
existing void API cannot satisfy both safely.

The checked-scope change is a prerequisite, not the optimization itself. Before
implementation, enumerate every enter/leave call site and classify its thread,
VM lifetime guarantee, and error propagation. Internal interpreter, baseline,
and Mid-tier native callback scopes should inherit the already-admitted owner
scope; they must not become fresh public entries or repeat a global map lookup.
Owner-loop settlements and Promise jobs must enter only from their matching
realm/context owner. In particular, current initialization order must be
specified as a state transition so a failed bootstrap can drain partial heap
state on its creating thread. Preserve raw-value validation at public/FFI
ingress throughout this migration; a checked execution scope proves which VM
owns execution, but it does not make an arbitrary caller-supplied pointer a
valid managed object.

The current direct TLS-entry caller inventory is grouped by its execution
boundary below. It covers calls to both the public bridge and the private
implementation in project `src/`; it does not count generated machine code or
indirect calls through callbacks. Every group must migrate before unchecked
TLS entry can be removed.

| Caller group | Direct source sites | Current thread/lifetime premise | Migration and failure path |
|---|---|---|---|
| VM bootstrap and module load | Standard-library registration uses an owner-checked bootstrap scope; module-load TLS context remains separately audited. | Creation establishes the mandatory owner before this boundary; module loads are expected to run on that same owner. | Bootstrap admission failure performs local construction cleanup. Public module load rejects wrong-thread entry before changing module state. |
| VM run, step, and host call | `vm.cpp`: `vj_vm_run`, `vj_vm_step`, `BaselineVMContext`, `NativeTierVMContext`, and native call dispatch | The product caller and nested tiers are assumed to execute on the owner. | Public run/step/call admit one scope before state access; nested tiers inherit it. A rejected public call returns a typed status, while a tier callback reports failure through its existing call result. |
| Interpreter and compiled tiers | `interpreter.cpp`, `baseline_compiler.cpp`, and seven mid-tier wrappers use the RAII scope; a few `vm.cpp` dispatch paths remain. | The active frame carries a VM pointer; scope admission now checks owner identity for native calls. | Keep one admitted frame scope across dispatch and propagate failure through the tier result. |
| Promise and libuv completion | Promise reaction jobs, libuv settlement/rejection, and worker `after` callbacks use the RAII scope. Ownerless reaction jobs clear TLS; ownerless task/libuv callbacks preserve the existing context, matching their former behavior. | Jobs carry a raw VM pointer but are dequeued by their per-VM event loop; libuv callbacks enter through an owner-checked `UvRealm`. | On admission failure, reject the associated Promise and do not invoke VJ code. A retained context generation and explicit closing protocol remain future lifecycle work. |
| HTTP transport and application host | Native HTTP listener and owner-poll paths still contain raw TLS swaps; `application_runner.cpp` and `vm_event_loop_host.cpp` use checked scopes. | Listener callbacks are invoked synchronously from the owner polling loop; this premise is not yet enforced at every raw entry. | Add owner admission before request state access and polling; return or report a deterministic host error before touching VM state. |

`vj_vm_native_enter_impl` currently has no failure channel, so changing only
its body cannot safely reject a foreign thread: callers would still run the
VM operation after receiving an ambiguous previous-TLS pointer. The migration
must replace the enter/leave pair with an explicit admitted scope at each
external boundary, then remove nested TLS swaps. The grouped inventory above
is the migration ledger, not evidence that any current callback is safe.

The owner lifecycle contract is:

| State | Required invariant | Allowed transition |
|---|---|---|
| `initializing` | The VM context, owner identity, heap, root registry, and owner queue exist before the first managed allocation or standard-library registration. | Owner thread enters initialization; successful bootstrap publishes `running`. Any failure drains partial state on the owner, then reaches `destroyed`. |
| `running` | Only the owner thread may enter VM code, mutate managed heap/roots, settle promises, or touch VM-local feedback. Foreign threads may submit immutable work records or opaque retained-handle operations to the owner queue. | Owner begins shutdown and changes state to `closing`. |
| `closing` | New user work is rejected. Existing native workers may finish only by publishing VM-free completion records. The VM context and owner identity remain valid. | Owner closes resources and drains worker completions, event-loop callbacks, promises, task roots, and native-tier state, then enters `drained`. |
| `drained` | No callback, completion, retained handle, or root may refer to the VM. No worker may publish another completion. | Owner destroys heap/context storage and publishes `destroyed`. |
| `destroyed` | The VM pointer and all values/handles derived from it are invalid. | Terminal. |

Synchronous VM APIs are owner-thread-only and return an explicit wrong-thread/state error when that condition can be reported. A cross-thread shutdown request is a separate thread-safe enqueue operation; it never destroys the VM on the requesting thread. A synchronous destroy entry point is owner-thread-only and must not free state if owner-side shutdown cannot complete. This resolves the current `void` destroy ambiguity: the next-major API exposes checked owner-only destruction plus an explicit asynchronous shutdown request, with no implicit cross-thread entry or silent continuation after a failed shutdown. The dependency order for closing network realms, DB completion handles, promises, tasks, tiers, and heap storage must be encoded in the owner context rather than an unordered callback map.

Execution entry and cross-thread control are distinct capabilities. A worker may request an owner-loop wakeup or cancellation through a thread-safe API that takes a retained VM handle; it may not install that VM in its thread-local execution context. `vj_task_uv_wakeup_for_vm_impl()` is an existing example of explicit-target control that does not enter VM code, although its raw `VjVM*` argument still lacks the lifetime generation required by the new contract. Generic current-context APIs remain owner-thread-only. This separation preserves useful control-plane concurrency without permitting concurrent mutation or using TLS as an implicit VM-identity channel.

The cross-thread request queue also owns VM lifetime admission. Each accepted request transfers a retained VM-context lease into the queue; shutdown closes request admission before draining accepted leases. Destruction reports success only after the queue is empty, all worker completions have been published or cancelled, and all owner resources and roots are gone. If loop closure or a resource shutdown fails, destruction returns an error and preserves the `closing` context so the owner can finish or diagnose teardown; it must not free the VM behind a live callback. A request using a raw `VjVM*` after the owner has destroyed it is invalid by contract, so the new API needs a retained opaque VM handle for cross-thread requests and an explicit release operation. The old `void` C entry points cannot express these outcomes and are removed or replaced in the next-major ABI migration rather than silently kept as a second lifecycle path.

## Evidence from the current implementation

### Verified linked-image owner-thread profile, September 26

A new diagnostic run used the ordinary default `vj run vjblog/api.vj`
selector with the populated SQLite fixture, 300,000 validated requests,
concurrency 4, and one validated warmup request per route. The launcher
reported `selected=linked-image`. All measured responses passed the
body/header/status contract. The uninstrumented benchmark driver reported
9,223.85 requests/s and 0.13013 process CPU ms per validated response.
These values describe a VJ-only diagnostic run, not a new paired Node result.
The driver output is
`/tmp/vjblog-profile-run-2026-09-26.json`; the separate 12-second
Instruments Time Profiler capture is
`/tmp/vjblog-time-profiler-2026-09-26.trace`. The trace includes process
environment metadata, so it must be sanitized before inclusion in a
shareable evidence bundle. The sanitized summary and benchmark report are
retained under `docs/research/evidence/vj-value-boundary-2026-09-26/`.

The Time Profiler export contains 10,739 running-thread samples, including
9,624 on the service main thread. Among those main-thread stacks, 1,833
(19.0%) contain `registered_object_contains` and 1,821 (18.9%) contain
a `runtime_feedback` symbol; these sets overlap and must not be added.
After assigning registry stacks first, 981 samples (10.2%) remain in
feedback stacks without the registry marker. The leading main-thread
exclusive leaves include 307 samples directly in
`registered_object_contains`, 305 in
`vj_runtime_feedback_record_call`, and 237 in
`get_or_create_operation`. A sample in a containing stack does not
establish that the entire sample weight was spent in that function.

### Mid-tier deoptimization metadata lifetime, September 26

Parallel VM-suite failures were traced to a use-after-free in
`baseline_tier_invoke`. A `MidTierExecutionScope` ended when generated code
returned, while `baseline_frame.deopt_state` still referenced frame
descriptors owned by the selected `VjMidTierCode`. `mid_tier_poll` could then
publish a replacement and destroy that code before
`vj_vm_restore_mid_tier_frames_impl` consumed the descriptors. The VM now holds
the activation lease through frame reconstruction and releases it before
feedback observation and replacement polling. On successful execution, it
captures code size before releasing the lease, then performs feedback and
polling after the borrowed code metadata is no longer needed.

This matches the ownership property, rather than copying the implementation,
visible in V8: its deoptimizer retains a handle to the compiled `Code` object
while reading deoptimization data and reconstructing translated frames.
Sources: [V8 deoptimizer implementation](https://chromium.googlesource.com/v8/v8/+/f94e906baee748a565bd38cbc3d85cf5f0a04087/src/deoptimizer/deoptimizer.cc),
[V8 deoptimization data](https://chromium.googlesource.com/v8/v8/+/HEAD/src/deoptimizer/deoptimization-data.h).
VJ currently uses raw pointers into code-owned descriptors, so its equivalent
invariant is to keep the selected code object alive until recovery has copied
all required frame state.

Verification on September 26: the clean default-parallel command
`zig build test-vm test-async test-cpp20-runtime test-cpp20-vm` passed with
exit code 0 (`test-vm` 437/437, `test-cpp20-vm` 189/189,
`test-cpp20-runtime` 10,559/10,559, and `test-async` passed). `zig build` and
`git diff --check` also passed. No performance result is attributed to this
correctness repair.

Source inspection explains why the registry is repeatedly reached:
`include/vj/value.hpp` sends generic-object checks and boxed-integer
classification through `vj_gc_is_registered_object*`;
`src/vm/value.cpp` implements that check with a process-global recursive
mutex and a page/hash membership lookup. The same tagged value type crosses
the public C++ embedding API, VM execution, and native-runtime boundaries. This is a
representation/trust-boundary problem, rather than proof that swapping the
hash table or removing one lock call would close the Node gap. The selected
design remains checked host ingress plus an owner-proven internal value.
The next implementation gate is the complete value-bearing API inventory
and its root/retention ledger; only then can VM-internal predicates stop
consulting the process-global registry. The separate feedback-site lookup
requires its own measured design decision after that boundary is sound.

The Node control was also profiled on the same populated three-route
fixture, using its ordinary `node` process and 1,000,000 validated requests
to keep a ten-second Time Profiler window within steady load. Its diagnostic
run reported 22,747.28 requests/s and 0.0441 process CPU ms per validated
response. The capture contains 6,175 main-thread running samples, 2,692
(43.6%) of whose stacks include SQLite. The corresponding VJ capture has
no main-thread SQLite stack marker; 674 of 1,115 other-thread samples include
SQLite. This is an expected scheduling distinction: the Node control uses
synchronous SQLite on its event-loop thread, whereas VJ dispatches database
work to workers. The traces must not be divided to estimate a cross-runtime
SQLite speed ratio: they are separate diagnostic runs with different
observation windows and request totals. They do establish that Node spends
a large fraction of its owner-thread CPU on database work while VJ's owner
thread spends material sampled time on value validation and feedback. The
sanitized Node report and summary are in the same evidence directory.

The matched 100k-request, concurrency-16 populated VJBlog run measured 6,089 req/s and 16.8 s process CPU for VJ, versus 23,405 req/s and 4.49 s CPU for Node. All response bodies validated, but the Node control uses synchronous SQLite while VJ uses async worker/pool calls, and that VJ round's artifact selection was not recorded; this is strong product-path evidence, not clean attribution to language/runtime alone. A separate five-round VJ-only run later reached 8,305–8,716 req/s with 14.95–15.65 s CPU, showing that run-to-run and build-state differences matter. See the raw profiled pair (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/profile-100k.json`), Node control (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/node-express-equivalent-profiled-100k.json`), and five-round VJ run (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/gc-diagnostic-clock-fix-100k-5round.json`).

The earlier five-second macOS sample collected during a 100k/concurrency-16 VJ run reported top-of-stack counts for allocator malloc, Mid-tier `GraphBuilder::build`, feedback observation, allocator free, `getenv`, and managed-object registration lookup. Those counts were not a complete CPU attribution. A newer Time Profiler capture has per-sample weights, main/other-thread separation, and JIT-range mapping; it supersedes the older counts for hotspot ranking. It is still one diagnostic capture, and the benchmark manifest does not prove artifact selection or pin the source revision, so it cannot be used as a causal A/B result.

The strongest current hotspot evidence comes from the ordinary default-lane 100k/concurrency-16 run: all 100,000 response bodies validated, but artifact selection was unverified. During an 8-second Time Profiler capture, 7.824 CPU-seconds of running-thread samples were recorded: 6.676 seconds on the service owner and 1.148 seconds on other threads. JIT range events covered the same process and capture window; 288 ms of owner samples mapped uniquely to VJ-generated code, 67 ms were conservatively ambiguous, and no sampled unknown JIT address remained. Leading owner self frames were:

| Self frame | Sample weight | Owner share | Interpretation |
|---|---:|---:|---|
| `registered_object_contains(VjObj const*)` | 294 ms | 4.40% | Global object-registry membership validation on hot VM/runtime paths. |
| `vj_runtime_feedback_record_call(...)` | 246 ms | 3.68% | Call-target and argument feedback recording; required tiering evidence. |
| `(anonymous namespace)::get_or_create_operation(...)` | 178 ms | 2.67% | Bytecode-offset hash lookup/allocation inside feedback recording; overlaps the preceding row and must not be added to it. |
| `baseline_tier_invoke<false>(...)` | 148 ms | 2.22% | Tier/frame dispatch and guards, spread across many call sites. |
| `vm_cached_global_cell(...)` | 109 ms | 1.63% | Runtime global/module-cell lookup. |
| `scalar_call_mismatch_index(...)` | 98 ms | 1.47% | Baseline/native call-shape validation. |
| `vj_free_object_impl(...)` and `vm_mark_object(...)` | 97 ms / 95 ms | 1.45% / 1.42% | Object retirement and GC marking; separate from the already-fixed page fragmentation. |

Resolving the frame references in the exported Time Profiler table shows 1,243 ms of owner-thread self samples attributed to mutex symbols. Of these, 934 ms (14.0% of owner-thread sample weight) have a stack containing `registered_object_contains` or `vj_gc_is_registered_object_impl`; 299 ms are in feedback/baseline-dispatch stacks, and 10 ms fall into other stacks. The mutex-symbol samples are exclusive leaf samples, distinct from the 294 ms sampled directly in `registered_object_contains`; together they identify a material lock-heavy registry call path, not a proven speedup ceiling. The 934 ms figure is stack attribution, not a count of lock acquisitions or measured wait duration. The registry callers include runtime-feedback classification, object-shape observation, generic object allocation checks, and GC entry. Thus the primary architectural mismatch is broader than one public predicate: a process-global recursive-mutex-protected registry is serving as a common type/liveness oracle inside the trusted VM hot path. This strengthens the value-boundary redesign as the first runtime architecture target, while retaining external validation at ingress. The profile does not prove that removing this cost alone closes the Node gap.

**Safety constraint exposed by the profile:** this registry currently answers both “does this address name a registered object of the expected family?” and “is this possibly stale raw value safe to dereference?” Those are separate questions. Directly reading `VjObj::type` after checking only the NaN tag is safe only for a value whose producer and liveness are already guaranteed by the VM. The proposed boundary therefore has two independent proof obligations: checked conversion for caller/native-owned input, and a complete root/lifetime rule for every VM-owned reference that can remain in a C++ temporary, feedback record, continuation, runtime registry, or generated-code register across an allocating safepoint. Object ownership, allocated-object membership, and GC liveness must not be treated as synonyms. The initial implementation should retain the registry on untrusted/diagnostic paths until each internal owner has a proven invariant; it must not replace it with a raw-pointer or page-range guess.

**Root-cause synthesis:** the mutex is not merely an inefficient membership
index. In the VM representation, `VJ_TAG_OBJECT` is not a sufficient proof of
payload provenance or concrete type. `vj_value_object()` always emits that
tag for a raw `VjObject*`; `vj_value_obj()` emits it for every `VjObj` family
that has no dedicated tag, including boxed `VJ_OBJ_INT64` and interfaces.
`vj_is_int()` and generic-object predicates therefore consult the registry
before safely reading the header. Public `VjValue` can also be constructed
from arbitrary 64-bit bits, so a tag-only dereference would accept forged or
stale payloads. Separately, `src/runtime/vj_native_runtime.cpp` implements an
independent native value classifier and ownership system; it is a second value
domain that must be explicitly marshalled, not assumed to share VM pointer
provenance. Replacing the mutex with a faster global index would preserve the
ambiguous VM representation and keep hot predicates coupled to external
provenance.

The default-selector attribution captured on 2026-09-26 confirms how this
representation boundary becomes repeated work. `classify_value()` in
`src/vm/runtime_feedback.cpp` checks `vj_is_int()` before `vj_is_obj()`.
For a generic `VJ_TAG_OBJECT` value other than boxed `VJ_OBJ_INT64`, both
predicates call `registered_object_contains()`: first to reject or accept the
boxed-integer family, then again to establish generic object membership.
Each probe takes `g_gc_registry_mutex` and checks the owning GC page or the
registered-object hash table. `vj_runtime_feedback_record_call()` invokes this
classification for observed arguments at many ordinary request call sites.
In the verified linked-image run, exclusive samples attributed 187 ms to
`registered_object_contains()`, 194 ms to call-feedback recording, and 169 ms
to feedback-site lookup over 8.404 seconds of owner-thread samples. The
caller map distributes those helpers across route, request, response, and
repository functions. These are sampled self costs, not inclusive totals or
a complete savings estimate. They establish one repeated boundary mechanism,
not that it alone explains the Node gap.

A five-pair ordinary-path A/B tested combining the generic-object membership
and type reads into one checked registry critical section. Every VJ round used
the linked image selected by normal `vj run`; all 20,000 responses per round
passed body and header validation. Against the separately rebuilt baseline,
the candidate changed median CPU-per-response ratio from 3.43x to 3.38x,
throughput ratio from 0.461x to 0.464x, and p95 ratio from 2.295x to 2.292x.
The per-round ranges overlap, and the exact candidate executable was not
retained. This does not establish a repeatable gain, so the candidate code was
removed and no performance credit is assigned. The raw baseline and candidate
reports are retained under
`docs/research/evidence/vj-value-boundary-2026-09-26/paired-benchmarks/`.

The V8 source review confirms that feedback is assigned to bytecode slots and
stored in a function-owned `FeedbackVector`; VJ's feedback-site lookup is
already keyed by stable bytecode offset. That mechanism does not explain the
remaining cost seen in this capture. V8's heap pointer and handle guarantees
also cannot justify removing VJ's registry check while public raw `VjValue`
construction remains supported. The useful architectural direction remains a
provenance-aware private VM value contract plus checked embedder ingress, not
a local classifier shortcut. See the official [V8 feedback-vector
implementation](https://chromium.googlesource.com/v8/v8.git/+/main/src/objects/feedback-vector-inl.h)
and [bytecode builder](https://chromium.googlesource.com/v8/v8/+/refs/heads/main/src/interpreter/bytecode-array-builder.cc).

The structural root is therefore the shared generic tag serving both as a
trusted VM value and as an untrusted pointer-shaped host payload. Replacing
the registry with a faster index would reduce lookup cost while preserving
the trust-domain conflation. The architecture decision is to first close
checked host ingress, VM ownership, and root lifetime so internal operations
can use one provenance-safe value contract. Keep registry checks at checked
embedding/FFI boundaries until that producer and root ledger passes; do not
remove them from shared predicates as an interim speed patch. The separate
feedback-offset hash lookup remains a measured follow-up, not part of the
value-boundary migration.

The architectural repair is to make the internal value encoding and producer
contracts unambiguous before selecting a lookup data structure. The confirmed
VM producer/consumer facts are:

| Source path | Current behavior | Migration consequence |
|---|---|---|
| `allocate_object()` → `vj_object_new()` / `vj_interface_new()` | Allocates a VM-owned object when a VM is current, or links it to the null-owner process list `g_objects` otherwise; both paths register object membership. The VM collector sweeps only a VM-owned heap; host-side aggregate cleanup is explicit through `vj_free_all_objects()`. | Keep the VM heap and null-owner host heap as distinct ownership domains. The latter needs an explicit retirement/API policy; it cannot silently become a VM-local pointer. |
| `vj_value_obj()` | Encodes strings, arrays, functions, and closures with dedicated tags; remaining object families share `VJ_TAG_OBJECT`. | The tag identifies a broad representation family, not concrete type or ownership. Boxed `int64` currently requires header inspection. |
| `vj_value_object()` | Encodes a `VjObject*` directly as `VJ_TAG_OBJECT`, with no validation at construction. It is used by VM execution, stdlib wrappers, startup restore, and host-visible C APIs. | Constructors must be restricted to trusted VM context; embedding inputs must not create internal pointer values from raw bits. |
| `VjValue` public representation | Exposes a raw `uint64_t bits` field and APIs accept `VjValue`. | Public ingress must migrate to checked scoped/persistent handles before internal tag-only classification is sound. |
| `src/runtime/vj_native_runtime.cpp` | Defines another classifier and native payload ownership tables. | Treat it as a separate value domain until an explicit, typed marshal boundary is implemented and tested. |

Every producer must ultimately be assigned to exactly one domain: owner-VM
managed value, owner-VM immediate scalar, typed native capability, checked
embedding handle, or retired/invalid legacy representation. An internal
managed reference may be classified from its canonical encoding and header
only after its producer and GC-root lifetime are trusted; an embedding or
native capability must be validated against its own owner/generation table
before conversion. No foreign pointer may be represented as an internal
managed-object pointer. This adapts a boundary principle from V8 and Lua, not
their full representations. V8's indirect handles place roots in scope slots
that a moving collector can update, at the cost of slot indirection. V8's
direct handles avoid that slot cost but are restricted to stack use and depend
on conservative stack scanning. Lua's C API exchanges values through indices
into a state-owned stack and promotes values that outlive a call into explicit
registry references. VJ's current collector is non-moving, so importing V8's
moving-pointer indirection into every VM value is not justified. The selected
adaptation keeps compact `VmValue` values and explicit VM root maps, uses
scope-rooted handles only at the embedding boundary, and reserves a generation
table for persistent host references. This preserves the locality benefit
while making the host lifetime contract explicit ([V8 handle design](https://chromium.googlesource.com/v8/v8/+/refs/heads/lkgr/docs/heap/handles.md),
[Lua stack API](https://www.lua.org/manual/5.4/manual.html#4.1),
[Lua persistent references](https://www.lua.org/manual/5.4/manual.html#luaL_ref)).

The public-header survey confirms that raw `VjValue` ingress is not isolated to
one call function. `include/vj/vm.hpp` exposes call arguments and callees,
global reads/writes, stack push/pop, task submission, await-rejection payloads,
and returned-value release. Additional value-bearing surfaces exist in
collections, concurrency, FFI, introspection, debugger, and C++ view headers.
These must be classified as supported embedding APIs, private runtime
interfaces, or retired contracts before migration; changing only `vj_vm_call`
would leave other raw-bit routes open. The exact exported-symbol and consumer
inventory remains an explicit Phase 1 deliverable.

The migration gate is therefore a producer/consumer ledger, not a speculative
lock-free registry experiment. It must account for constructors and decoders
in interpreter, baseline and Mid-tier code, native runtime, FFI,
startup-image restore, stdlib wrappers, async roots, and public APIs; record
which heap owns each allocation and which root keeps it live across a safepoint;
then define one canonical internal representation plus explicit boundary
conversion. Until that ledger closes, registry membership remains required
where raw or mixed-domain values can arrive. Once the contract is implemented,
profile the ordinary request path again to measure how much of the observed
registry cost actually disappears and what larger cost becomes dominant.

The same sample gives feedback layout a separate, bounded target. `vj_runtime_feedback_record_call` and `get_or_create_operation` account for 424 ms (6.35%) of exclusive owner samples; this is self-sample CPU and the components are disjoint, although one function calls the other. Stable site IDs with sparse payloads could directly target the 178 ms lookup portion, while preserving the recorder's required type/target evidence. First measure the actual linked module's site and payload counts. The top JIT-mapped VJ source self frame is `dispatchRoutePhase` at 25 ms (0.37% of owner samples), while most mapped optimized code is below that. This is evidence against making Express route matching the first redesign target. Full sanitized inputs are the JIT-range map and profile summary (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.summary.json`), raw Time Profiler samples (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.time-profile.xml.gz`), JIT lifecycle events (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.jit-events.jsonl`), and the profiled benchmark record (unavailable retained target: `../research/evidence/vj-default-http-node-runtime-2026-09-25/raw/vj-current-default-xctrace-jit-100k-20260925.benchmark.json`).

The profile therefore changes the working diagnosis: there is evidence of **runtime bookkeeping on hot calls** (allocation/free, frame feedback, tier graph construction, and object validity lookup), but not yet evidence that route matching is the culprit or that one of those costs alone explains the deficit. The default server benchmark uses only three ordinary routes and its endpoint contract is validated; earlier paired generic Express measurements also did not show an intrinsically slower VJ HTTP dispatcher. This evidence does not justify another route-specific fast path.

Source inspection identifies a concrete design mismatch worth testing. `VjRuntimeFunctionFeedback` already documents the V8 feedback-vector idea, but stores site feedback in `operations` plus an `unordered_map<bytecode_offset, slot>`; `get_or_create_operation()` performs a hash lookup during each feedback record. V8's `FeedbackVector` instead stores per-function feedback in slots addressed by compiler-known feedback metadata. VJ should test a per-function, compiler-assigned site index and owner-local preallocated feedback slots, so repeated observations update a known slot without hashing or growing containers. VJ still needs its current bounded polymorphic evidence and tier invalidation rules; the V8 structure is a mechanism to adapt, not a claim that VJ should copy its semantics. Source: [V8 `feedback-vector.h`](https://github.com/v8/v8/blob/main/src/objects/feedback-vector.h); VJ owner: [`runtime_feedback.cpp`](../../src/vm/runtime_feedback.cpp).

The second structural target is generic value validation: `registered_object_contains()` acquires `g_gc_registry_mutex` and probes the global object registry/page map. The internal/local/persistent domain split below remains necessary: remove that check only for values already proven to be internal to an owning VM; retain scope-epoch validation for local embedding values and generation/owner/kind validation for persistent values at the boundary. Do not replace the lock with an unvalidated raw-pointer test.

The representation contract is also inconsistent across execution tiers:

- `include/vj/value.hpp` uses three tag bits and puts strings, arrays, functions, closures, generic objects, and boxed wide integers in different or shared tag families. `vj_is_obj`, `vj_is_object`, `vj_is_int`, and `vj_as_int` sometimes query the managed-object registry.
- `src/runtime/vj_native_runtime.cpp` has a separate value classifier and native object registries. Native `vj_is_obj` accepts several tag families directly, while boxed-object predicates consult thread-local sets, dynamic-handle tables, or a mutex-protected process-lifetime vector.
- Public C++ `VjValue` is constructible from raw 64-bit bits and exported VM entry points accept it. Consequently, removing membership checks from every consumer without moving validation to a defined ingress boundary would turn malformed bits into unchecked pointers.
- GC ownership and object type are separate facts, but current generic-value predicates use registry membership as both a safety test and a type-discovery mechanism.

There was a separate encoding correctness issue to resolve before expanding the NaN tag namespace. `vj_value_double()` copied IEEE bits verbatim, while `vj_is_double()` treated values matching the positive quiet-NaN mask as tagged. Therefore positive quiet-NaN encodings overlapped the VJ tag namespace. The source-level reproduction showed that the canonical positive quiet-NaN was classified as a tagged value, not a number. The focused fix now reserves positive QNaN patterns for tags, canonicalizes every NaN entering `VjValue` to the negative-sign half of the IEEE NaN space, and includes the sign bit in tag discriminants. It covers the public inline value predicates, native runtime boxing/unboxing, Promise/network/DB/L5 tag consumers, baseline and Mid-tier emitted tag guards, and LLVM generic-float packing/decoding. Tests cover positive, negative, and signaling NaNs and reject misclassification as object tags. This repairs the known constructor/boxing paths; it does not yet prove every foreign caller that manually forges raw `VjValue` bits or every independently versioned serialized/native ABI boundary.

**Correction evidence (2026-09-25):** the initial `test-vm` run reproduced the failure at `vj_is_double(quiet_nan)`. After central discriminator and producer changes, `zig build test-vm` passed 434/434, `zig build test-native-runtime-strings` passed 385/385 (including native float boxing/unboxing), `zig build --release=fast` succeeded, and `git diff --check` passed. These are correctness/build checks only; no performance credit is assigned. A complete raw-bit ingress/artifact compatibility audit and ordinary-path benchmark remain required.

## Cross-runtime mechanisms and their limits

| Runtime | Relevant mechanism | VJ lesson | What must not be copied by analogy |
|---|---|---|---|
| V8 | Tagged small integers/pointers, compressed references within a cage, and dedicated mechanisms for external-pointer safety | Make the fast in-heap representation and external-pointer trust boundary explicit; metadata and address-space constraints can support fast decode | Pointer compression alone is not stale-handle validation, and V8's cage/security model is not a drop-in NaN-box patch. Sources: [`tagged.h`](https://github.com/v8/v8/blob/main/src/objects/tagged.h), [pointer compression](https://v8.dev/blog/pointer-compression) |
| Go | Span/page metadata, size classes, heap bitmaps, and runtime-controlled pointer production | Heap metadata is efficient when the runtime owns allocation/layout and can answer questions from a known span/object slot | Go heap bitmaps describe allocation/type/GC scanning; they do not certify arbitrary host-supplied pointer bits. Sources: [`mheap.go`](https://go.dev/src/runtime/mheap.go), [`mbitmap.go`](https://go.dev/src/runtime/mbitmap.go) |
| Lua | `TValue` carries a value and an explicit runtime type tag; VM operations classify by the value representation | A small embeddable VM benefits from a direct, canonical value contract rather than type probing through global object ownership tables | Lua's value width/layout and collector are different tradeoffs; adopting its tag layout does not solve VJ's C ABI and async ownership boundary. Source: [`lobject.h`](https://github.com/lua/lua/blob/master/lobject.h) |
| Swift | Type-erased existential containers carry inline or boxed payload plus type metadata and witness tables; concrete generic paths can keep statically known values specialized | Type erasure needs explicit metadata and lifecycle operations, but belongs at polymorphic boundaries; VJ's interpreter/JIT should keep one compact dynamic `VmValue` rather than add an existential box to every operation | Swift's ARC/value-witness ABI and generic specialization solve different ownership and static-type problems. Do not copy existential layout or reference counting into VJ's tracing-GC VM. Sources: [Swift ABI stability manifesto: existential containers](https://github.com/swiftlang/swift/blob/main/docs/ABIStabilityManifesto.md#existential-containers), [Swift runtime metadata implementation](https://github.com/swiftlang/swift/blob/main/stdlib/public/runtime/MetadataImpl.h) |
| Rust | Raw-pointer dereference validity and provenance are explicit unsafe-boundary obligations | Treat arbitrary pointers as untrusted until a boundary establishes ownership/lifetime; do not disguise address bits as a proof of validity | VJ is a GC language and cannot inherit Rust's borrow-checker guarantees by documenting pointer provenance. Source: [`std::ptr` safety and provenance](https://doc.rust-lang.org/std/ptr/) |

These sources inform invariants only. Before implementation, record upstream commit IDs and exact symbols used; rolling branch URLs are discovery links, not immutable evidence.

## Boundary audit update (2026-09-25)

The public/runtime call-site inventory confirms that the current registry check is **not yet an enforceable trust boundary**. It is embedded in generic inline predicates (`vj_is_obj`, `vj_is_object`, and boxed-int recognition) called by both VM-internal code and APIs callable by host code. A predicate therefore cannot distinguish “VM-produced value, already owned by this VM” from “arbitrary 64-bit value supplied by an embedder.” Removing the lookup globally would weaken safety; keeping it globally taxes internal traffic.

The public C++ VM surface accepts raw `VjValue` on host ingress paths: `vj_vm_call`/`vj_vm_call_value`, `vj_vm_define_global`/`vj_vm_set_global`, `vj_vm_push`, `vj_vm_task_submit`, `vj_vm_throw_value`, and await-reject construction. The wrappers delegate into implementation functions; `define_global`, `set_global`, and `push` currently store/copy the word without a common owner/kind validation step. `call_value` classifies the raw callee; generic-object tags reach registry validation, but string/array/function/closure predicates are direct bit checks, so a forged pointer in one of those families is not made safe by the generic-object membership test. This means the acceptance contract must be designed at API ingress, before optimizing internal classification—not inferred from where the current mutex happens to be reached.

The corresponding egress surfaces include call results, `get_global`, `pop`/`peek`, task error values, iterator/collection reads, introspection/debugger results, and startup-state entry. Raw `VjValue` is also used inside runtime and native callbacks, while public headers expose constructors/extractors directly. Therefore an opaque-handle migration has broad source scope; it cannot be “fixed” by changing one inline predicate. The internal direction is clear: checked host-facing adapters validate and root/transfer values once, then pass VM-owned values through interpreter, JIT, feedback, GC, and collection code. Cross-VM/native-owned values remain a separately typed boundary representation rather than being treated as managed pointers.

### Public API break is already authorized by the migration contract

The maintained [C++20 embedding guide](../api/cpp20-embedding.md) defines `include/vj/**/*.hpp` as the embedding surface and calls the completed migration breaking. The B9/B10 ledger is checked complete, including its release notes; the current release identity is `v1.0.0-beta.1`. That migration converted project-owned C APIs to C++20, but it did **not** remove raw `VjValue` from the supported C++ embedding surface. The [version policy](../project/VERSIONING.md) reserves further public removals for a major release. Therefore raw-value removal must be planned as a new major-line API break, not misreported as an unfinished B9 task or silently folded into the completed v1 migration.

**Decision:** do not preserve raw `VjValue` as a supported embedder compatibility path. Move internal representation declarations out of the installed public surface; expose opaque scoped/persistent values and typed callback contexts there. Keep raw values only in source-private runtime/compiler headers and the narrow generated-code ABI, each with its own internal version identity. Record this as a breaking public API change for the next major release line and provide the embedder port guide before that line ships; no raw compatibility adapter or fallback is introduced. This resolves the API direction without selecting final C++ syntax or bit layout.

The current public raw-value surface is larger than the VM wrapper and must be migrated by ownership family:

| Family | Current public examples | Boundary treatment |
|---|---|---|
| Constructors, predicates, extractors | `value.hpp`: `vj_value_obj/string/array/function/closure`, `vj_is_*`, `vj_as_*`, `vj_value_*` | Keep internal forms private. Public code receives typed constructors/accessors on `LocalValue`; object references cannot be built from caller-supplied pointers or bits. |
| VM ingress | `vm.hpp`: call/call-value/task-submit, global define/set, push, throw/reject | Accept values from the active VM scope or retained handles; validate owner/kind and establish roots before entering internal execution. |
| VM egress | call/task results, global get, pop/peek, task error, iterator and collection reads | Return scoped locals; require explicit promotion for persistence. Scope exit invalidates locals and removes their roots. |
| Native callback ABI | `VjNativeFn`, `VjStdlibFn`, scalar native callbacks, `VmGuard::register_native` | Split trusted private runtime callbacks from public `EmbedderCallback(NativeCallContext&, span<const LocalValue>)`; no ambient current-VM inference for embedders. |
| Heap-shaped public structs | arrays, objects, closures/upvalues, `VjList/Set/Map`, task/channel records | Make internal layouts source-private. Public collections and task APIs use opaque values/handles with explicit owner and close/retain semantics. Retire duplicate or non-executable legacy surfaces instead of wrapping their raw layout. |
| Reflection, debugger, FFI, startup | `introspection.hpp`, `vm_debug.hpp`, `ffi.hpp`, `startup_state.hpp`, L5 callback records | Consume scoped locals at their public edge; internal implementations receive trusted values only after checked conversion. Native pointers/resources remain typed capabilities. |

This is a contract-family map, not an exhaustive symbol-by-symbol deletion ledger. A raw text search is not sufficient to create that ledger: it mixes embedder ingress/egress, VM-internal runtime-native callbacks, state layouts, and compiler/JIT transport. The exact declaration families confirmed so far are recorded below. The remaining ledger must be generated from the curated installed-header allowlist and linked/exported surface, then checked against source call sites; it must not classify every occurrence of `VjValue` as a host boundary.

#### Confirmed declaration families and ownership

| Header family | Representative declarations or data | Classification | Next-major disposition |
|---|---|---|---|
| `vm.hpp`, `vm_view.hpp`, `vm_cpp20_scaffold.hpp` | `vj_vm_call`, `vj_vm_call_value`, global define/get/set, stack push/pop/peek, task submit, throw/reject helpers; `VmGuard` and C++20 scaffold wrappers | Host-facing VM operations currently carrying raw values | Replace with explicit `ValueScope`/`LocalValue`/`PersistentValue` operations and typed results. Remove wrapper methods that only forward raw values. |
| `value.hpp`, `value_view.hpp` | Public one-word `VjValue`; constructors, predicates, extractors; `ValueView::raw`; value formatting, equality, array and string accessors | Mixed: runtime representation plus host-callable utilities and exposed object layouts | Move representation and pointer constructors private. Re-express supported inspection/manipulation through scoped typed accessors; no arbitrary-bit import. |
| `stdlib.hpp`, `math_lib.hpp`, `time_lib.hpp`, `string_lib.hpp`, `array_lib.hpp`, `io_lib.hpp`, `regex.hpp` | `VjStdlibFn` and declarations shaped as `VjValue(VjVM*, VjValue*, int)` | Runtime-native callback declarations, not automatically public embedder callbacks | Keep a trusted private runtime-entry ABI with internal values. Do not wrap each stdlib invocation in host handles. |
| `vm.hpp`, `value.hpp` native registration | `VjNativeFn`, `vj_vm_register_native`, scalar tagged callbacks | Mixed contract: the same callback type is used for runtime registrations and host registration | Split private `RuntimeNativeEntry` from explicit-context public `EmbedderCallback`; provide no ambient VM inference to embedders. |
| `stack.hpp`, `callframe.hpp`, `baseline_compiler.hpp`, `mid_tier_compiler.hpp`, `interpreter.hpp`, `ir.hpp`, `native_abi_signature.hpp` | Operand slots, call frames/upvalues, generated-code arguments/root arrays, IR payloads | Internal execution/compiler/generated-code transport | Keep `VmValue` compact under a versioned, owner-checked runtime ABI. Exclude these declarations from installed headers; do not add host-handle conversions to interpreter/JIT traffic. |
| `collections.hpp`, `collections_view.hpp`, `concurrency.hpp` | Raw-value collection operations, view accessors, scheduler tasks/channels/wait records | Legacy host-shaped container API mixed with internal/retired scheduler state | Inventory consumers; retire unsupported duplicate surfaces and replace supported collections/tasks with VM-owned typed handles and explicit lifecycle. Do not bless the old layouts by wrapping them. |
| `introspection.hpp`, `vm_debug.hpp`, `ffi.hpp`, `l5.hpp`, `startup_state.hpp` | Value coercion/field APIs, debugger values, FFI marshalling, L5 results/callback arguments, startup values | Host-facing diagnostic, foreign-call, and artifact boundaries | Classify each operation by whether it is supported embedding API, private implementation, or retired. Use scoped values at retained host boundaries and artifact-specific relocatable values at serialization boundaries. |
| `runtime_feedback.hpp`, `workflow_vm.hpp`, `pgo.hpp` | Feedback values, workflow adapter values, type/profile records | Primarily internal observation/compiler/product-adapter transport | Keep internal where provenance is VM/compiler-owned; move out of installed surface. Any true foreign value enters through its owning checked boundary. |

This classification is based on declarations and call conventions, not just filenames. For example, a `VjValue` parameter on a stdlib callback that is registered by the runtime is not equivalent to `vj_vm_define_global` accepting a caller-supplied value. The former is a candidate private hot-call ABI; the latter is an embedder trust boundary. The exhaustive ledger still has to enumerate individual public declarations, their link visibility, callers, owning implementation, tests, and final disposition before implementation begins.

#### Raw-value boundary ledger: first-pass API families

The following is a source-confirmed family ledger, not yet the final
symbol/export manifest. Wrapper declarations and their canonical implementation
owners are listed together so the same edge is not counted twice.

| Direction and family | Confirmed declarations | Current implementation/ownership behavior | Required disposition |
|---|---|---|---|
| Host ingress: direct calls | `vj_vm_call`, `vj_vm_call_value`; `callCpp20`/`callValueCpp20` | Public wrappers delegate to `src/vm/vm.cpp`; caller supplies raw argument arrays and, for value-call, the callee. No common checked conversion precedes execution. | Accept `LocalValue` arguments/callee from the active VM scope; keep a source-private direct-value entry for trusted runtime callers. |
| Host ingress: VM storage | `vj_vm_define_global`, `vj_vm_set_global`, `vj_vm_push`; matching `VmGuard` and C++20 scaffold methods | `src/vm/vm.cpp` stores/copies the raw word into VM-owned cells or stack. `push` transfers a returned-root pin if present, but that is not validation of arbitrary incoming bits. | Validate runtime identity/kind and root before storing. Make push consume a local or retained handle with explicit transfer semantics. |
| Host ingress: task/error payloads | `vj_vm_task_submit`, `vj_vm_task_submit_opts`, `vj_task_set_close_on_cancel_files`, `vj_vm_throw_value`, `vj_vm_make_await_reject_error` | Task submission copies and roots accepted raw words in task records; throw/reject paths store or settle the payload in VM error state. These paths have distinct existing checks and lifetimes. | Convert host locals to owner-VM values before queue admission or exception storage; use a private trusted form for VM-originated Promise/DB/network errors. |
| Host ingress: callbacks | `vj_vm_register_native`, `vj_vm_register_native_ex`, public `VjNativeFn(int, VjValue*)` | Same callback type serves public registrations and runtime/stdlib registrations; callback gets no explicit VM context and exchanges raw tagged words. | Split public `EmbedderCallback(NativeCallContext&, span<const LocalValue>)` from private runtime-native ABI. |
| Host egress: VM values | `vj_vm_get_global`, `vj_vm_pop`, `vj_vm_peek`, `vj_vm_call` result, `vj_vm_call_value` result; matching `VmGuard` global/stack accessors and C++20 call wrappers | Call results are recorded in returned roots and released with `vj_vm_release_returned_value`; global reads and stack pop/peek do not acquire the same lease, and pop removes the VM stack root. | Return scope-rooted `LocalValue`; require explicit `PersistentValue` promotion for retention beyond the scope. Remove value-specific manual release from ordinary results. |
| Host egress: task/L5 results | `vj_vm_task_error_value`; `VjL5ExecutionResult::value`; `L5ExecutionResultView::value()` | L5 argument values are checked against the live VM registry or marshalled through a native wire format; non-scalar L5 results carry an execution owner released by `vj_l5_execution_result_release`. Task error values are extracted as raw words. | Return scoped locals or persistent handles under an explicit result owner; keep native wire values separately typed and preserve deterministic release. |
| Host ingress/egress: exceptions | `vj_vm_throw_value`, `vj_vm_make_await_reject_error`, `vj_exception_value`, `vj_exception_value_with_payload` | Exception payloads can originate at host APIs or trusted stdlib/runtime call sites; factories and throw wrappers transport raw words into exception state. | Split checked host construction from private trusted runtime propagation; exception payloads remain rooted by the owning VM until catch/clear/teardown. |
| Host ingress/egress: reflection/debugger | `vj_introspection_coerce`, `vj_introspection_field_get[_authorized]`, `vj_introspection_field_set[_authorized]`; `vj_debugger_set_var`, `vj_debugger_eval`, `vj_debugger_set_object_field`, `vj_debugger_list_fields` | Public inspection and mutation APIs accept or return raw values; debugger state also stores `VjValue` snapshots while paused. | Require an owner-scoped debug/reflection session; expose scoped values and explicit field mutation results. Keep debugger snapshots rooted for the pause lifetime. |
| Host ingress/egress: FFI | `ffi_call_vj`, `ffi_marshal_to_c`, `ffi_marshal_to_vj` | `src/runtime/ffi.cpp` marshals between raw VM values and foreign ABI values; pointer results may be represented as integers, not managed references. | Use checked locals for VJ operands/results; represent foreign pointers only as typed FFI capabilities, never as managed object references. |
| Host ingress/egress: standalone collections | `vj_list_*`, `vj_set_*`, `vj_map_*`; `ListView`/`SetView`/`MapView` raw-value operations | `src/stdlib/collections.cpp` owns separate manual-allocation layouts that are not canonical GC objects; methods accept/store/return raw `VjValue`. | Decide support from consumer inventory. Retire these layouts or redesign them as explicit standalone host containers; do not imply VM ownership or lifetime. |
| Host ingress/egress: startup state | `VjStartupStateGlobalSelector`; startup serialize/restore calls | The codec serializes relocatable graphs and excludes process pointers, but its selector currently receives raw values. | Keep the relocatable image format; invoke selection through an owner-scoped view whose value cannot escape the serialization scope. |
| Public raw representation | `VjValue::bits`; `vj_value_*`, `vj_is_*`, `vj_as_*`; `ValueView(VjValue)` and `ValueView::raw()` | Inline constructors permit arbitrary pointer-backed values, and predicates/extractors expose representation details directly to consumers. | Move raw representation and pointer constructors behind private headers; public consumers use typed constructors/accessors over scoped values. |
| Internal runtime-native ABI | `VjStdlibFn`, stdlib `VjValue(VjVM*, VjValue*, int)` declarations, VM/JIT/IR/stack/root records | Runtime registrations and generated execution currently use the same raw `VjValue` envelope as host APIs. They are not host ingress merely because declarations are currently installed. | Migrate source-private runtime/compiler signatures and storage to distinct `VmValue`; preserve compact machine representation without implicit conversion. Public adapters use `VjLocalValue`/`VjPersistentValue`; runtime-internal calls use private typed signatures. |

Canonical VM implementation owners confirmed in source are `src/vm/vm.cpp`
for call/global/task/value/error behavior, with thin interop units such as
`vm_call_interop.cpp`, `vm_globals_interop.cpp`, `vm_task_interop.cpp`,
`vm_stack_access_interop.cpp`, and `vm_exception_state_interop.cpp`. FFI,
L5, reflection, debugger, and standalone collections have separate owners.
This maps the principal value directions but does not close every declaration:
`startup_state` restore callbacks, collection view method sets, debugger result
buffers, exception factories, native entrypoint error channels, and all
per-platform exported spellings still require declaration-level enumeration
and caller ownership review before the API manifest can be frozen.

One additional supported callback ingress is easy to miss: `VjNativeFn` is publicly declared as `VjValue(int arg_count, VjValue* args)`, and `vj_vm_register_native` accepts that function type. That API carries raw tagged words and omits an explicit VM/call context. A complete boundary redesign must replace it together with `VmGuard`'s raw global/stack methods and `ValueView::raw()`. Recommended embedding callback shape: explicit `NativeCallContext`, a span of scope-bound argument values, and typed `Result<LocalValue, NativeError>`. This follows V8's callback-info/handle-scope model and Lua's explicit `lua_State*` stack API, while removing ambient thread-local VM lookup from host callbacks.

Do **not** make the safe embedder `LocalValue` adapter the internal stdlib callback ABI. `VjNativeFn` is also the central native-entry function-pointer ABI used by runtime/stdlib registrations (the current graph shows 40 registration callers). Split it into two explicit contracts: private `RuntimeNativeEntry(VjRuntimeNativeContext&, span<const VjValue>)` for trusted VM-owned values, and public `EmbedderCallback(NativeCallContext&, span<const LocalValue>)` for host code. Runtime-native arguments/results stay raw internal words and incur no handle-table conversions; crossing from or to embedder code converts once at the callback boundary. This is an API redesign plus a hot-call convention redesign, but keeps the correctness boundary out of the hot path.


**Public API correction:** the checked-in C++20 migration ledger says the supported embedding surface is C++20-only and that standalone C headers were deleted (B9, verified 2026-08-23). A current header inventory agrees: `include/vj/` contains 622 `.hpp` headers and zero `.h` headers. The repository guidance previously misdescribed the surface as a stable C public API; `AGENTS.md` now records the C++20 headers and requires API-specific linkage/version verification. This correction is **not** proof that low-level raw-value symbols have disappeared: `value.hpp` exposes the one-word `VjValue`, `ValueView::raw()` exposes it, and `VmGuard` methods accept and return it. The C++20 migration and its deletion gates are complete; raw-value removal is a separate next-major break governed by the version policy, not a remaining B9 task.

The physical header boundary is broader than that API description suggests, and the tooling confirms that this is structural rather than a documentation-only ambiguity. `scripts/checks/migration/check_cpp20_public_headers.py` walks every `*.h` and `*.hpp` recursively below `include/vj/` and compiles each one; it has no curated public-header allowlist. `scripts/build/release/stage_artifacts.sh` copies every top-level entry in `include/vj/` recursively into each release bundle. The embedding guide consequently names the whole `include/vj/**/*.hpp` tree as public. The current tree has 622 `.hpp` files and 298 `*_impl.hpp` files. Implementation declarations, internal `VjValue` plumbing, and embedding wrappers therefore share one shipped include root, and a consumer can include an implementation header directly. The present header check proves standalone compilability, not public-surface intent or ABI compatibility; recursive packaging makes those headers physically reachable regardless of their names.

A focused lexical census finds `VjValue` in 68 of the 622 headers: 36 are
named `*_impl.hpp`, while 32 are other headers. The non-`_impl` group spans
the actual embedder boundary (`value.hpp`, `value_view.hpp`, `vm.hpp`,
`vm_view.hpp`, `vm_cpp20_scaffold.hpp`, `l5.hpp`, and `l5_view.hpp`),
standard-library callback declarations (`array_lib.hpp`, `io_lib.hpp`,
`math_lib.hpp`, `regex.hpp`, `stdlib.hpp`, `string_lib.hpp`, and
`time_lib.hpp`), legacy or mixed collection/FFI/concurrency/debug surfaces
(`collections.hpp`, `collections_view.hpp`, `concurrency.hpp`, `ffi.hpp`,
`introspection.hpp`, `vm_debug.hpp`, and `startup_state.hpp`), and execution
internals (`baseline_compiler.hpp`, `callframe.hpp`, `callframe_view.hpp`,
`interpreter.hpp`, `ir.hpp`, `runtime_feedback.hpp`, and `stack.hpp`). The
remaining four token hits are in `io.hpp`, `mid_tier_compiler.hpp`,
`native_abi_signature.hpp`, and `workflow_vm.hpp`; they require declaration-
level classification rather than assuming that every textual hit is a public
value API. This is a token census, not a count of exported declarations: some
hits are struct fields or internal execution layouts, and it does not establish
which symbols ship from each library. The executable migration ledger must
therefore be generated from a curated header manifest plus parsed declarations,
then joined to source call sites and per-platform export tables; extending this
`rg` result into a hand-maintained symbol list would still miss overloads,
templates, transitive includes, and generated ABI edges.


#### Declaration-level refresh (2026-09-27)

The Clang AST inventory now parses all 622 shipped headers, including 78
headers with direct value-related spellings. It records 780 declarations and
fields with zero parse errors: 630 functions, 28 methods, 5 constructors,
13 aliases, and 104 fields. An exact C-link-name comparison found 18 matches
in the available application-runtime archive. The archive SHA-256 is
`e7b22c1d58469fde1fee819f3f9a402a2a33584a373fd42963f5015c1e278d42`.
This does not count C++-mangled declarations or prove supported ABI status;
the archive also lacks a manifest proving it was built from the current dirty
header tree. The refreshed machine-readable inventory is
`raw-value-header-declarations.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/raw-value-header-declarations.json`).

This closes syntax extraction for the current header tree, not the Phase 0
ledger. The remaining join is declaration-to-definition, actual caller and
root-lifetime classification, plus per-platform exported-symbol provenance.
No public/private value API boundary should move until those joins are complete.

A lexical declaration-to-definition sweep initially missed 88
`VjValue`-bearing implementation names. Source inspection showed that these
functions are defined through object-like preprocessor aliases, including in
`src/vm/callframe.cpp` and `src/stdlib/collections.cpp`. The aliases map the
88 declarations to 11 owning translation units. Querying those units through
their recorded `compile_commands.json` arguments and Clang's preprocessed AST
found all 88 source definitions, with no missing definitions or owner-unit
mismatches. This closes definition existence for that macro-remapped subset
only; direct definitions, inline functions, generated interop wrappers, and
non-`vj_` C++ methods still need declaration-level mapping. The compile
commands database contains 2,027 entries. Caller and root-lifetime evidence
still requires a separate ownership trace; symbol presence alone cannot close
that contract.

A second Clang AST pass confirmed 139 public-name standard-library interop
wrappers across six translation units. Their macro bodies forward the raw
`VjValue*` argument array and raw `VjValue` result directly to the namespaced
implementation; they add no host-value validation, scope root, or lifetime
transfer. A source search found no internal product callsites beyond these
wrappers and their declarations, but external use remains unknown because the
headers are shipped without an explicit API/export allowlist. These functions
are therefore an unproven legacy embedding surface, not an established hot
request path or safe optimization target. The wrapper AST inventory is
`raw-value-interop-wrapper-ast-20260927.json` (unavailable retained target: `../research/evidence/vj-value-boundary-2026-09-26/raw-value-interop-wrapper-ast-20260927.json`); it confirms definitions, not supported ABI or external adoption.

The generated-code exception is **not established by source evidence yet**. The release-staging comment says native introspection registration needs the public C++ runtime type contract beside the executable. However, `write_native_introspection_registration_source()` in `src/codegen/native_codegen.cpp` emits only `<stddef.h>`, `<stdint.h>`, and an explicit `extern "C"` declaration for `vj_metadata_register_artifact`; the generated registration translation unit does not include a VJ header. Its observed link dependency is that runtime symbol, not a C++ type declaration. This disproves the comment as evidence that generated registration requires the entire shipped header tree, but it does not prove that no other generated-object workflow uses bundled headers. In contrast, `docs/api/cpp20-embedding.md` explicitly defines the full `include/vj/**/*.hpp` tree as the supported source-embedder surface, so the packaged headers do have a documented SDK role even though the generated registration source does not consume them. Treat generated artifact requirements and the distributable embedder SDK as separate dependency inventories. The next-major curated API must update the embedding guide, public-header gate, and release manifest together; retain only headers required by the deliberately supported embedder contract.

A local export-table inspection reinforces the need for a separate ABI inventory. On the available arm64 macOS `ReleaseFast-llvm-static-none` artifact at `zig-out/targets/aarch64-macos.27.0...27.0-none/ReleaseFast-llvm-static-none-macos-compiler-be517a00aa80cf81/lib/libvj_native_link_shared.dylib`, `dyld_info -exports` reports 6,031 exported symbols; 1,171 exported spellings begin with `vj_`, 2,463 are Itanium-mangled C++ names, and the set also contains bundled dependency symbols such as SQLite, libuv, and mbedTLS. These categories overlap and are descriptive counts, not a declaration that every export is erroneous or externally supported. This artifact has no adjacent shared-runtime provenance manifest tying it to the current source revision, so the count is exploratory evidence only; it is not a release audit or a cross-platform result. The available linker/build sources do not provide an explicit export allowlist for this shared runtime. Therefore header inventory cannot stand in for the runtime shared-library ABI: the export redesign must identify symbols referenced by generated applications, symbols intentionally supported for embedders, and implementation/vendor exports, then constrain each platform's shared-library export set accordingly. A release-grade inventory must be regenerated from provenance-stamped artifacts for every supported platform and compared with the declared ABI manifest. Header visibility, link export visibility, and supported API status must be recorded as three separate facts.

#### Native function dispatch and executable export root cause

A real generated executable gives a better-scoped observation than the shared-runtime sample. Using the available ReleaseFast CLI, `vj build examples/demos/hello.vj --emit exe -o /tmp/vj-generated-abi-hello-20260925` succeeded on arm64 macOS. `dyld_info -exports` reports 9,754 defined exports in that executable, including 2,778 spellings beginning with `vj_`; the two counts overlap by design. This is a build/symbol-table observation, not a startup-performance result. The current app build uses `-export_dynamic` on the macOS LLD path and `--export-dynamic` on Linux LLD; the system Linux linker path adds `-rdynamic`. The source comments tie this to runtime lookup of generated function and call-contract metadata.

The dependency chain is now source-confirmed:

1. The native runtime's `native_dispatch_lookup_symbol_impl(name)` delegates to process-wide dynamic-loader lookup. Handler invocation, handler existence checks, reflected method calls, and reflected call-by-name use this name lookup.
2. `native_dispatch_lookup_signature_impl(name, ...)` constructs `__vj_dispatch_meta_<name>` and also looks that global up through the dynamic loader.
3. The LLVM backend already emits a `VjNativeDispatchRecord` per defined function containing its relocated callable pointer, signature, and optional call-contract pointer. It emits a module table and load/unload constructors that register and unregister the table.
4. That table cannot yet replace the loader lookups: a record has no source-level function name, `native_dispatch_lookup_symbol_impl` never consults it, and the backend separately emits each `__vj_dispatch_meta_*` global with external linkage.

The architectural opportunity is to make the runtime's module registry the canonical VJ name-to-entrypoint and signature index, while reserving OS dynamic-loader symbol visibility for a narrow native ABI. Extend or replace the compiler-owned table so each VJ entry has a stable module-local name, address, signature, call contract, and module lifetime identity. Reflection and handler dispatch resolve through the owning runtime/application context; JIT keeps its own module lookup contract. Registration and unregistration must be atomic with respect to calls, and unloading must wait for active calls to quiesce. Duplicate names across modules must follow the language/module resolution contract rather than loader search order. The generated per-function metadata globals can then be private data consumed through the registry. Do not simply add a name field and linearly scan process-global tables on every call: select and measure a module-local index structure, and account for index construction, memory, startup registration, multi-application isolation, duplicate names, dynamic module unload, and call-site latency.

The ownership audit narrows the required context model. `VjNativeCallContract::owner_identity` is populated from the compiler's call-type-graph identity; the VM validates it against `BCCallTypeGraph.identity`. It is therefore a type-graph integrity key, not an application, VM, or module namespace. `VjNativeDispatchTable` has no module identity, source-level names, or owning VM, and the current registry is a process-global linked list protected by a spin lock. Its generation counter invalidates thread-local lookup caches globally. Reusing `owner_identity` as a dispatch owner would conflate unrelated identities and is incorrect.

VJ exposes multiple VM instances, and `vm_stdlib_dispatch.cpp` keeps the active VM in thread-local state so isolated VMs do not cross worker boundaries. A separate API contract restricts a module with process-local code relocation to one live VM. These facts establish that VM ownership is a real boundary, but do not establish that every native dispatch path is isolated: the native handler ABI (`vj_call_handler` and `vj_handler_exists`) receives only a name and has no VM/context parameter; it resolves through the global loader namespace. In contrast, reflection starts from `VjFunctionInfo`, which already carries `artifact_identity` and `artifact_id`, but the native reflection lookup discards these and resolves only the function name. The metadata registry also uses artifact identity for function lookup. These are distinct contracts: artifact-scoped reflection can resolve by stable artifact/function identity, while name-based handler dispatch needs an explicit runtime/application visibility context (or an explicit single-native-application-per-process restriction that is validated and documented). Process-global loader order is not a valid language-level name-resolution rule.

Consequently, the next-major design must define a `NativeRuntimeContext` (or equivalent explicit owner) before implementing the registry. It owns the loaded native module graph, each module's immutable name-to-entry/signature index, publication generation, and unload/quiescence state. Name-based handler lookup receives that context; artifact-specific reflection carries artifact identity through to lookup; callable-pointer metadata uses a context-local pointer index. Any thread-local cache must include the owning context and its generation, rather than a process-global generation alone. The context lifetime must outlive all calls and cached entries, and module removal must first prevent new admissions, wait for in-flight calls, invalidate context-local caches, then release image-owned metadata and code. This is a design requirement, not a claim that VJ currently supports native multi-application isolation or safe concurrent unload.

This direction is consistent with two mature mechanisms, with important scope differences. Go's runtime keeps function/program-counter metadata in module-owned `moduledata` tables and validates the `pclntable` format; this provides runtime metadata without making every Go function an operating-system dynamic export ([Go `runtime/symtab.go`](https://go.dev/src/runtime/symtab.go)). That table is for PC/function metadata rather than VJ's name-to-callable semantics, so VJ should adapt module-owned metadata and lifetime, not copy Go's layout. LLVM documents that default visibility on Darwin makes globals visible to other modules and recommends hidden default visibility plus explicit interface annotations for shared-library APIs ([LLVM visibility rules](https://llvm.org/docs/LangRef.html#visibility-styles), [LLVM interface export annotations](https://llvm.org/docs/InterfaceExportAnnotations.html)). Apple's linker also supports `-exported_symbols_list` to hide every global symbol except an explicit list ([Apple `ld` manual](https://keith.github.io/xcode-man-pages/ld.1.html)). In VJ, those linker controls are enforcement tools after VJ dispatch no longer depends on exported implementation symbols; applying them first would break reflection and dynamic handler behavior.

**Design decision for the next-major runtime ABI:** replace VJ function-name/signature discovery through loader symbol names with an explicit module-owned dispatch registry; do not keep `-export_dynamic` as a substitute for the registry. Preserve explicitly declared host/runtime bridge exports and the separately specified foreign FFI lookup behavior. This is a design direction, not an implementation or performance claim. Before implementation, close the registry ownership model for one process hosting multiple applications, native modules and unload, module name collisions, static linked executables, shared libraries, and in-process JIT. Then measure a full `vj build` artifact and cold process startup before and after the ordinary product path change; verify reflection, task handler lookup, typed call contracts, dynamic module load/unload, and output equivalence.

The next-major migration must therefore replace both broad mechanisms with one explicit public manifest: release staging installs only manifest entries; the public-header gate compiles only those entries; an internal-header gate compiles private headers in their owner build context; and generated-code headers are separately versioned and installed only for the generated-object toolchain. CI should reject an undeclared header in the installed tree and compare exported symbols against the ABI manifest for each supported platform. Do not move files first and discover generated-code or downstream include dependencies afterward; close that dependency inventory as part of Phase 0.

That surface inspection resolves one important design point: the current C++ wrapper is not an abstraction boundary for trust or ownership. `ValueView` is documented non-owning, accepts any raw `VjValue`, and returns the raw word through `raw()`; `VmGuard` forwards raw words into VM globals and stack APIs and returns raw words from them. A real redesign must change these wrapper contracts together with the lower-level API, or the unchecked raw path remains publicly reachable. The wrapper change must land with the next-major handle contract, with downstream migration instructions prepared before that major release. `docs/project/VERSIONING.md` and `docs/project/RELEASE.md` also contain stale C-API wording that should be synchronized when the API change is scheduled.

### Embedding boundary recommendation

Create one deliberately small, curated installed C++ API surface and make everything else physically private. Public include roots should contain the VM/runtime guards, scoped `LocalValue`/`ValueScope`/`PersistentValue`, typed embedder callback context, and stable enums/results only. Move runtime/compiler/VM `*_impl.hpp` declarations and raw `VjValue` internals behind source-private headers; do not maintain a denylist of forbidden headers under a publicly shipped root. Change release staging to install only this curated surface. Keep any generated-code ABI in a separate minimal, versioned private-to-the-generated-artifact header rather than exposing the VM implementation headers to embedders. The header-compilation gate should follow the curated allowlist, while a separate internal-header gate compiles source-private headers in their real owner context.

This is the necessary first migration boundary before changing value types: otherwise the old raw interface remains reachable and any safety/performance result can be bypassed. It also gives future language/runtime refactors freedom to change internal layouts without treating every implementation header as a compatibility promise.

### Scope and persistence contract

The handle model has two distinct lifetimes and one owner rule:

| Handle | Storage and identity | Validity | Thread rule | Failure on misuse |
|---|---|---|---|---|
| `LocalValue` | Opaque reference to a slot in an active `ValueScope`; the scope is bound to one runtime-context identity and a monotonically increasing scope epoch. A primitive may be stored inline, but still carries its scope identity. | Valid until that scope closes. Nested scopes close in LIFO order; closing invalidates every local from that epoch, regardless of whether its payload is immediate or managed. | Read, create, promote, and pass only on the VM owner thread. | Return `expired_scope`, `wrong_runtime`, `wrong_thread`, or `wrong_kind` before inspecting a managed payload. |
| `PersistentValue` | Opaque tuple of runtime-context identity, table slot, and slot generation; the table slot is a GC root. | Valid until explicit release or runtime shutdown. Reuse increments generation; a slot at generation exhaustion is retired instead of wrapping. | Resolve and mutate only on the owner thread. A foreign-thread release enqueues a release record carrying a retained context lease; it never edits the VM root table directly. | Return `stale_handle`, `wrong_runtime`, `wrong_thread`, or `runtime_closed`; never fall back to raw bits. |

`ValueScope` owns a contiguous logical range in the context's root arena. The
arena may grow by adding stable chunks, but must not invalidate live slot
indices or pointers borrowed by a single synchronous callback. The GC visits
only active managed-reference slots; closing a scope clears its range before
making it reusable. A `LocalValue` stores an opaque scope token and slot index,
not a pointer to a stack-allocated scope object, so checking an expired value
never dereferences a destroyed C++ wrapper. Scope epochs and runtime-context
identities are monotonic nonzero 64-bit counters; on exhaustion, creation
fails rather than reusing an identity. This is boundary-only validation and
does not add a lookup to VM-internal `VmValue` classification.

Promotion is an explicit owner-thread operation: validate the local's runtime
and active epoch, allocate a persistent slot, copy the current internal value
into that GC root, then publish the handle. If allocation fails, no handle is
published and the local remains valid for the rest of its scope. Release
clears the root before advancing the slot generation. Shutdown first closes
new scope/promotion admission, drains queued foreign releases and accepted
context leases, invalidates remaining persistent slots, and only then destroys
the root arena and heap. A retained handle cannot keep a destroyed VM alive;
it can only keep the context alive long enough for the owner to process its
release or shutdown record.

The public wrapper has no `raw()` or arbitrary-pointer constructor. Typed
accessors return `Result<T, ValueError>`; conversion to an internal value is
private to checked VM entry and callback adapters. Public embedder callbacks
receive an explicit `NativeCallContext` and same-scope locals; they cannot
infer the active VM from TLS. Runtime-native callbacks use a separate private
ABI and pass trusted internal values directly. This preserves fast internal
calls while making every host crossing identify its runtime, lifetime, and
failure behavior. Exact class names may change during API review, but these
identity, lifetime, and thread invariants may not.

For measured feedback, `vj_runtime_feedback_record_*` and `vj_runtime_feedback_observe_call_target/shape` are reached from interpreter/baseline execution and consume VM-produced values. Those are internal observations and should use trusted internal tags once that invariant is explicit. Today they use the same `vj_is_*` family, paying registry lookups to rediscover information that the owning VM should already guarantee. Feedback's dynamic-shape provider and HTTP frame values are separate capability domains; they must retain their own checked classifiers and never be reinterpreted as GC object pointers.

The feedback-site proposal has a separate prerequisite: no compiler-assigned `FeedbackSiteId` currently appears in the bytecode model or recorder ABI. The live implementation keys `operation_slots` by bytecode offset in an `unordered_map<uint32_t, size_t>`, and recorders call `get_or_create_operation(function, bytecode_offset)`. Offsets are also consumed by Mid-tier readers, diagnostics, serialization, and deoptimization. The migration therefore needs one immutable function-local catalogue carried by bytecode identity and validated at link/load; substituting a numeric ID only at the recorder would create parallel identities and risk wrong-site feedback.

### Current boundary classification

| Path | Current value provenance | Required architectural treatment |
|---|---|---|
| Interpreter stack, locals, globals after internal execution | VM-owned | Internal direct tag/type decode; no process-global membership lock per classification |
| Host calls, global define/set, push, task submission | Caller-controlled raw `VjValue` | Validate ownership/kind and root/transfer at one VM ingress adapter |
| VM results, global reads, pop/peek, task errors | VM-owned value crossing outward | Return a generation-checked host handle or define an explicit borrow/retain/release lifetime contract |
| Native callbacks and FFI | Mixed VJ, native, and foreign values | Typed conversion at the FFI/capability boundary; never infer GC ownership from arbitrary bits |
| HTTP frame values / dynamic shape provider | Authenticated capability token, not a GC object | Preserve its capability classifier and owner validation |
| Feedback recorders | VM-internal hot-path observations | Consume trusted internal values; keep external capability observations on explicit checked paths |

This audit rejects the one-line optimization “remove `registered_object_contains` from `vj_is_obj`.” The public contract direction is selected: remove raw `VjValue` from the supported embedder surface during the existing breaking C++20 migration, with no raw compatibility fallback. The exhaustive symbol ledger, exact handle types, and generated-code/native representation contract remain implementation prerequisites. Do not add a compatibility fast path before those ownership details are closed.

The current public value flow confirms why this must be a boundary redesign rather than just removal of one lock. `vj_vm_define_global()` and `vj_vm_set_global()` store the caller-provided `VjValue` directly in global cells; `vj_vm_push()` copies it to the VM stack and then releases any returned-value pin; and `vj_vm_call_value()` has no upfront validator over the callee and argument array. Its first callable check uses `vj_is_obj()`, which performs a registered-object check only for the generic OBJECT tag. String, array, function, and closure tags are otherwise accepted by tag-only predicates and unbox directly to payload pointers. The API returns raw words from global reads, stack pop/peek, and call results. Call results receive a returned-root record that requires explicit release, but global reads, `pop`, and `peek` do not establish an equivalent host-retention lease; a popped value is no longer in the physical VM stack. In addition, the native callback result path records pointer-tagged values as returned roots without an ingress validator. Therefore the registry is not a universal current safety boundary: it is an inconsistent type/liveness oracle for selected tag families, while egress lifetime also varies by API. The replacement must validate every host-supplied reference family once at ingress, establish the owner/root contract before storage or execution, and return an opaque scoped or persistent handle at egress. VM-internal entrypoints may use the trusted representation only after their provenance and root lifetime are established.

The GC path exposes the concrete consequence. `vm_mark_value()` in `src/vm/vm.cpp` sends any tag accepted by `vj_is_obj()` straight to `vm_mark_object()`. For STRING, ARRAY, FUNCTION, and CLOSURE tags, `vj_is_obj()` accepts the tag without checking whether the payload names a registered or live object. `vm_mark_object()` then reads `is_marked` and `type` through that payload. Since global cells, the physical VM stack, JIT root slots, and returned-value roots all feed `vm_mark_value()`, a caller-constructed tagged pointer can enter an ordinary root scan through an unvalidated public store. The current source therefore does not establish safe rejection of forged reference bits before GC dereference. This is a source-proven unsafe boundary, not a reproduced crash claim. It makes complete ingress validation and opaque egress handles a correctness prerequisite, not only a performance design choice.

### Concurrency surface: duplicate runtime and missing roots

The value boundary also reaches [`include/vj/concurrency.hpp`](../../include/vj/concurrency.hpp): `VjTaskFunc`, task arguments/results, channel buffer entries, wait entries, and select cases all carry raw `VjValue`. This is a separate cooperative green-task scheduler from the product `std.task`/Promise owner queue. The [language foundation contract](../plan/vj-language-foundation-long-term-tasklist-2026-07-29.md) explicitly says `std.task` executes owner-only and a future true multi-worker scheduler must be a separate API with explicit value/VM ownership. A source search finds no production caller of the old `vj_scheduler_create`/`vj_task_create`/`vj_channel_send` API outside its own interop definitions; its active consumers are the runtime concurrency tests. `build/compiler_core.zig` still compiles both generic scheduler translation units into the main artifact, so the dead subsystem also remains in the product build graph, although its presence alone is not proof of a measurable startup/runtime penalty.

This old surface is not merely an ownership gap: [the implementation](../../src/runtime/concurrency.cpp) shows that the scheduler never invokes `task->func` or assigns `task->result`; `switch_to_task` changes scheduler/TLS state but does not save or restore execution context. The public API therefore cannot execute the advertised green task. Its test suite checks creation, state labels/transitions, synchronization object state, and buffered scalar channel operations, but has no execution/result/join test that would catch the absent task invocation. On top of that, `scheduler_mark_roots_impl`, `task_add_gc_root_impl`, and `task_remove_gc_root_impl` are no-op stubs, while `channel_send_impl` stores raw `VjValue` in heap-allocated channel entries and `channel_recv_impl` returns it after freeing the entry. Task argument/result fields are likewise raw words. If these contain GC-managed objects, the declared scheduler root path does not keep them alive across collection. This is incomplete history, not a runtime worth repairing with more patches or inheriting into the new embedding boundary.

**Recommendation:** retire the generic green-task/channel API from the supported public surface unless a maintained product contract identifies a real consumer. Do not adapt it into `std.task`; that API already has a distinct owner-queue lifecycle and explicitly does not claim multi-worker callable execution. If a true multi-worker API is later required, design it separately around message/value ownership (e.g. serialized/send-safe values or explicit retained roots), never raw VM pointers shared across worker execution. Keep the tests only if they test a retained supported contract; otherwise remove tests and implementation together during the API purge. This is stronger and simpler than adding root-set patches to a scheduler that has no product callers and duplicates a different task runtime.

This finding widens the migration closure beyond `VmGuard` and `ValueView`: `collections.hpp`, `concurrency.hpp`, `ffi.hpp`, `introspection.hpp`, `vm_debug.hpp`, and `l5.hpp` expose or embed raw value words. Each surface must be classified as supported embedding API, private implementation, or retired contract; none may silently remain public merely because an existing test compiles it.

### Legacy collections are not registered runtime objects

The same audit found a direct representation break in [`src/stdlib/collections.cpp`](../../src/stdlib/collections.cpp). `vj_list_new`, `vj_set_new`, and `vj_map_new` allocate their containers with `vj_heap_alloc`, initialize an object header, and none calls `vj_gc_register_allocated_object`. `VjList` labels its header `VJ_OBJ_ARRAY`, so `vj_value_obj` encodes it with the language ARRAY tag and `vj_is_obj` accepts it by tag; that makes it look like a managed language array even though its storage is `items/count/capacity`, not `VjArray`'s `elements/count/capacity` layout. Set/map use the generic OBJECT tag, which `vj_is_obj` rejects because their pointers are absent from the GC registered-object index. Thus list and set/map fail in different ways; neither layout is a valid managed VM object. The C wrappers in this file also define `wrap_list`/`wrap_set`/`wrap_map`, which directly place these unmanaged pointers into `VjValue`; source search found no VM native-registration call for these wrappers, so they must be treated as a separate legacy ABI until their external consumers are inventoried.

The active [`std.collections`](../../stdlib/std/collections.vj) path also lacks
a canonical VM-managed Map/Set representation. Its typed map/set handles point
into process-global 64-slot tables, while the values they contain live in
separate native containers. The GC root callback does visit those values, but
it has no VM parameter or owner filter and therefore contributes every
collection's values to every VM mark phase. The detailed two-VM stale-value
and marking evidence is recorded in [Typed-collection stale-value
path](#typed-collection-stale-value-path) above; the key architectural point
here is that neither the handle nor the collection storage is owned by the VM
whose language code created it. The slot lookup and mutation code also has no
table-level synchronization. A fixed owner thread serializes one VM, but it
does not serialize two VMs owned by different threads; concurrent cross-VM
collection safety is therefore another contract that the current process-wide
store does not establish.

The VM registration unit also exposes a distinct legacy string-only
Map/Set/Vector API using process-global fixed-size tables and bare slot IDs.
That route has different value semantics and handle validation from the typed
Map/Set path. Together with the unmanaged pointer wrappers above, these are
three incompatible collection surfaces, not one canonical owner-VM-managed
representation. This corrects the earlier description of
`vm_stdlib_collections.cpp` as a canonical typed VM collection implementation;
source evidence does not support that description.

The standalone `VjList` is also laid out as `VjObj` with type `VJ_OBJ_ARRAY`, although its payload is `items/count/capacity`, while the GC array destructor interprets every registered `VJ_OBJ_ARRAY` as `VjArray` with `elements/capacity`. Registering this layout unchanged would therefore be invalid too. Its setters retain raw `VjValue`s without a GC root/barrier contract; both regex engines use this non-GC scratch list and then copy values to a real `VjArray`. That scratch use should be made explicitly non-object storage, and any values it retains across allocations must have an explicit root lifetime.

**Recommendation:** do not “fix” these surfaces by registering their current headers or loosening `vj_is_obj`. First define one owner-VM-managed Map/Set/List representation, its equality/hash and iteration semantics, and a root/write-barrier contract for all stored keys and values. Replace active `std.collections` integer handle tables with VM-owned collection values as a versioned language/bytecode ABI change; the handle must not be a process-global integer. Separately classify the unregistered C wrappers as supported host containers or retired API, and retain regex scratch storage only as non-object native storage whose temporary `VjValue`s are explicitly rooted while allocations may trigger GC. This is a collection-architecture migration, not a narrow wrapper repair.

## Required invariants

1. **Classify internal values from their encoding.** `isNumber`, `isString`, `isArray`, `isFunction`, and `isObject` on a valid internal value must not acquire a process-global lock or scan a process-lifetime object vector.
2. **Validate external values once, before use.** Public/embedding entry points must convert an opaque handle to an internal value only after checking slot, generation, owner/runtime, and kind. No unsafe legacy raw-value path is retained as a compatibility fallback.
3. **Do not conflate tag, liveness, ownership, or type.** A tag identifies a representation family; heap/handle metadata identifies ownership and generation; GC roots determine liveness; object headers or static type metadata determine concrete object type.
4. **Keep foreign addresses out of managed pointer encodings.** Native resources and externally owned objects use typed handles with explicit retain/release and cancellation semantics.
5. **Keep interpreter, baseline/JIT, async continuation, native runtime, and image restore on one value-format contract.** Tier transitions must not silently reinterpret a value using a tier-specific registry.
6. **Preserve checked behavior for stale and forged inputs.** Invalid, stale, cross-VM, wrong-kind, and malformed values fail before pointer dereference and never enter a GC root scan.
7. **Give IEEE-754 NaNs a disjoint canonical representation.** Every numeric NaN remains a number through arithmetic, native calls, FFI numeric conversion, serialization, and VM/native transitions. Tag decoding must include the full discriminant; NaN payload bits cannot alias null, booleans, integers, or references.
8. **Treat startup artifacts as a separate serialization format.** They serialize a relocatable value graph and reconstruct current-process internal values. Any format/ABI change bumps artifact identity/version and rejects old images; it does not preserve raw process pointers.

## Candidate designs

### A. Remove registry checks from `vj_is_obj` only — reject

This is an unsafe predicate-level shortcut. Generic OBJECT currently includes both `VJ_OBJ_INT64` and language objects. Publicly constructed raw bits can carry forged/stale addresses; native code has a distinct ownership table. It would erase a safety property without defining where it is re-established.

### B. Add a fourth NaN-box tag only — reject as the architecture

It may give wide integers or another value family a dedicated tag and reduce some type ambiguity, but the current layout has no spare sign bit: the sign participates in separating positive-QNaN tags from negative-sign canonicalized numeric NaNs. An additional tag must consume payload bits, rely on a separately proven narrower reference space such as a cage, or move to a different representation. It does not remove public raw-pointer validation, the native escaped-object scan, or independent VM/native ownership tables. It also requires a complete audit of positive/negative quiet/signaling NaNs, every tag decoder, generated code, serializers, and artifact identity. It can be an encoding detail only after the internal/local/persistent boundary contract is fixed.

### C. Use a lock-free page directory for every raw value — insufficient alone

A direct page/object-start lookup could replace a global mutex on some managed-pointer checks. It still cannot distinguish an old pointer from a new object reusing the same slot (ABA), does not naturally cover external/native objects, and leaves hot predicates coupled to address provenance. Consider it only as heap metadata beneath the internal-value invariant, not as the boundary model.

### D. Internal values plus scoped locals and persistent handles — recommended contract

Keep compact values for runtime-owned execution. Public C++ embedding calls use scope-bound local slots for ordinary argument/result exchange; slots are roots and are valid only within one VM scope epoch. APIs that must retain a value beyond that operation explicitly promote it to a generation-checked persistent handle. Promotion/resolution uses a per-VM indexed table, never a process-wide scan; release follows an explicit VM-owner transfer rule. Make constructors for object-valued locals private to the checked VM context, so external code cannot forge a managed pointer. Native tiers either use the same internal heap contract or typed native-handle tags; they do not reuse a generic OBJECT tag for unrelated address domains.

This is the candidate that cleanly separates the measured fast path from public trust checking while providing temporal stale-handle rejection. It remains a contract recommendation, not an approved concrete C++ API/bit layout. Whether internal managed values remain raw pointers or move to a cage/offset representation depends on the complete allocation and generated-code audit.

### VM owner entry is a prerequisite, not an assumed invariant

The current implementation does not yet enforce one owner-thread rule at the
common VM entry boundary. `src/vm/vm_context.cpp` keeps a process-global
`VjVM* -> std::thread::id` map, but `vj_vm_native_enter_impl()` only saves and
sets thread-local `current_vm`; it does not consult that map. Separately,
`VjVMTaskRuntime` stores its own `owner_thread`, and selected task/network APIs
check it. These are two ownership records with different enforcement points.
`allocate_object()` derives the heap owner from `current_vm()` and mutates
owner-local lists/counters, so a foreign-thread entry that reaches allocation
can violate the premise of the heap and collector even though later task APIs
may reject other operations.

The initialization order proves that the owner identity is not yet a VM-core
invariant. `vj_vm_create_impl()` enters the new VM to register standard-library
values before it creates `VjVMTaskRuntime` and calls
`vj_vm_native_register_owner_impl()`. That owner registration is conditional on
the task-runtime allocation succeeding; task-runtime allocation failure does
not fail VM creation. A VM can therefore execute its first managed allocations
before it has an owner-map entry, and a successfully created VM can have no
owner entry at all if the optional task runtime could not be allocated. Adding
an owner check directly to `vj_vm_native_enter_impl()` before correcting this
order would reject legitimate bootstrap work, while treating a missing entry
as permission would leave the heap invariant unenforced.

The current destroy order also unregisters the owner before task-runtime,
Mid-tier, event-loop, and native-tier teardown completes. A source trace now
confirms that this is an active VM-entry window, not merely a theoretical
possibility: `vj_task_uv_cleanup_vm_impl()` drains the DB completion handle by
calling `on_db_completion()` on the owner thread, which calls
`complete_work_on_owner()` for queued records. Completion settlement can enter
the owning VM and release task/promise values. `vj_vm_destroy_impl()` currently
unregisters the VM owner before this cleanup runs. The shutdown order therefore
permits a legitimate owner-thread callback to execute after owner unregistration.

There is a second lifecycle failure at the same boundary. `vj_vm_destroy_impl()`
ignores the boolean result of `vj_task_uv_begin_shutdown_vm()`. That function
returns false when called from a non-owner thread. Destruction nevertheless
continues and unregisters/frees the VM; `vj_task_uv_cleanup_vm_impl()` then
returns early on its own owner-thread check, leaving the UV realm and callbacks
that retain the VM identity without the orderly owner-side drain. This means
wrong-thread destruction is not safely rejected or transferred; it can leave
live asynchronous state referring to a freed VM. The public destroy function
currently returns `void`, so the next-major API contract must settle how a
wrong-thread destroy is reported and how shutdown is requested on the owner
thread. The implementation must not silently continue, leak a realm, or free
owner state while completion records remain.

The complete owner-side UV shutdown order is also now traced. Destruction marks
the realm closing; invokes its registered network-resource shutdown callbacks
(HTTP server, HTTP client, and transport realm); drains the dedicated native DB
executor; consumes any queued DB completion records on the owner; detaches
remaining futures; closes wakeup and completion handles; and runs libuv until
close callbacks finish and the loop closes. DB worker callbacks operate on
native work records and publish them to the realm queue; they do not settle
Promises or access VM values. VM settlement occurs in the owner-side completion
callback. The registered network shutdown callbacks tear down owner-realm
resources and remove their registries; any values or callbacks they retain
remain part of the resource lifetime audit. The VM owner context must remain
valid for this entire sequence and through task-runtime, event-loop, Mid-tier,
native-tier, and managed-heap destruction.

The callback container does not define a valid dependency order. `UvRealm`
stores shutdown callbacks in `std::unordered_map<void*, ShutdownFn>`, copies
that map into a vector, then invokes the copied entries in its iteration order.
The resource graph has real dependencies: HTTP server shutdown unregisters
transport readiness callbacks, HTTP client shutdown cancels task-UV deadlines
before the loop is closed, and transport shutdown closes shared handles. The
current API expresses no dependency edges, and hash iteration
does not guarantee a safe order. Even if individual calls currently fail
closed, the lifecycle contract is implicit and unprovable. Replace the generic
unordered callback bag with an owner-context resource graph that records
dependencies or explicit shutdown phases (application protocols before shared
transport before event loop); reject cycles at registration or construction.
The graph must still support module ownership without making the VM core depend
on HTTP types. This is a correctness and maintainability finding; no performance
gain is claimed from changing the registry layout.

The same split ownership appears in the source-level registries: HTTP server,
HTTP client, and transport each keep process-lifetime maps keyed by `VjVM*`,
while the UV realm separately tracks opaque shutdown callback registrations.
The next runtime context should own the per-VM service slots and their shutdown
graph. A process-global index may remain only as a synchronized ingress lookup
where an external callback begins with a VM identity; it must not be the
authoritative owner or lifecycle store. Its lookup cost and any effect on
ordinary request throughput need separate profile evidence before optimization
claims are made.

The worker pool adds a separate cross-VM shutdown coupling. `DbExecutor` is a
process-global bounded pool, but its `drain()` waits for the entire shared queue
and every active job. Destroying VM A therefore waits for unrelated DB work
owned by VM B, even though `UvRealm::db_pending` already tracks outstanding
work per realm. The correct design keeps a shared pool for bounded resource
use, as libuv does, but gives each owner context its own admission state,
outstanding-job count, completion queue, and shutdown fence. Closing VM A stops
new A submissions and waits only for A's accepted jobs; it must neither stop
the process pool nor wait for B. This is a lifecycle/isolation correction, not
a throughput claim. The [libuv thread-pool contract](https://docs.libuv.org/en/v1.x/threadpool.html)
confirms why the shared pool is useful (worker resources are shared while
completion returns to the submitting loop) and why owner-scoped completion
accounting still belongs above it.

The completion callback path had inconsistent Promise checkpoint semantics.
`complete_promise()` only publishes a settlement and leaves microtask execution
to the owner boundary. On failure, `reject_promise()` used to call
`event_loop_pump_owner_once_impl()` inline while still inside
`complete_work_on_owner()` and the libuv callback stack. That pump drained queued
checkpoints and invoked the host pump, so a failed DB/FS operation could execute
language continuations reentrantly. This was corrected: both success and
failure now publish only; normal owner-loop checkpoints execute continuations
later. VM destruction is abortive with respect to language
callbacks: once quiescing begins, no new user continuation or host callback is
run. Accepted native work is joined through the per-context fence, its native
result resources are destroyed, and its VJ result is discarded/cancelled rather
than materialized into a VM that is closing. Pending owner microtasks are
discarded by context teardown under their registered discard rules. Graceful
application-level completion belongs before VM destruction, while the VM is
still in its running state.

**Implemented and verified:** `reject_promise()` in
`src/stdlib/task_libuv.cpp` now publishes rejection without pumping the owner
event loop from the libuv completion callback. A focused regression in
`tests/unit/test_cpp20_runtime.cpp` failed against the prior behavior because
queued microtasks ran inline, then passed after the correction. The full
`test-cpp20-runtime` suite passed 10,491/10,491 tests. This closes only the
completion-callback checkpoint inconsistency. The lifecycle state machine,
per-context worker fence, abortive shutdown contract, and tier-publication rule
remain design targets and are not implemented by this change.

The owner-context lifecycle is therefore specified as ordered states rather
than a sequence of best-effort cleanup calls:

| State | Admission and permitted work | Exit condition |
|---|---|---|
| `Running` | Public VM entry, VJ callbacks, new async work, and normal Promise checkpoints are allowed on the owner. | Owner requests close. |
| `Quiescing` | Reject new host entry, task submission, and resource registration. Stop listener/application ingress. Do not start new VJ callbacks. | Existing service shutdown hooks have been collected. |
| `ClosingServices` | Run dependency-ordered HTTP/client/transport shutdown while the VM context and UV loop remain valid. Hooks are restricted to native resource cleanup; they cannot invoke VJ code. | All per-context service hooks complete. |
| `DrainingNativeWork` | Wait for this context's accepted native jobs only. Workers publish opaque completion records; owner-side teardown runs native destructors and drops results without invoking VJ `after` callbacks or Promise checkpoints. | This context's accepted-job count reaches zero. Other contexts' work does not delay this transition. |
| `ClosingLoop` | Cancel/detach outstanding task handles, close loop handles, and run only native close callbacks until the loop is closed. No callback may enter or enqueue work for the VM. | No handle, request, callback, or completion record retains the context. |
| `DestroyingRuntime` | Join tier/compiler workers, discard unpublished tier products, release async roots and VM components, destroy the heap, then invalidate the owner context. | All owner ledgers are empty and the VM allocation is released. |

Each transition is monotonic and owner-thread-only. Failure before
`DestroyingRuntime` leaves the context in a retryable closing state with its
memory intact; it must not proceed to free the VM. `vj_vm_destroy` in the
current API cannot express this contract, so the next-major API needs a
result-returning `close()` and a separately named owner-executor shutdown
request. Per-context job counts are decremented exactly once when each accepted
work record is either completed or cancelled; the process-wide executor itself
is not stopped by one context's close. Async completion handlers must check the
context state before result conversion, callback invocation, settlement, or
queue publication.

This also resolves an inconsistency in tier teardown: Mid-tier teardown joins
workers and discards unpublished compilations, while `native_tier_destroy()`
currently polls and publishes a completed promotion immediately before freeing
the tier. Under `Quiescing` or later, all tiers follow the Mid-tier rule: join,
reclaim native compiler products and leases, publish no new callable into a VM
that will be destroyed.

The remaining VM component teardown confirms the same affinity requirement.
`vm_task_runtime_destroy()` releases returned-value roots back into the VM and
cancels/destroys pending Promise records. `native_tier_destroy()` joins its
compiler worker and then polls/publishes a completed promotion through the
owner-side install path before freeing tier state. Mid-tier teardown joins its
workers before discarding pending compilation products and module leases. These
workers perform compilation or hold native snapshots; they are not authorized
to publish into or destroy VM state. Thus the owner thread must serialize the
full teardown, while worker joins are synchronization points inside that
owner-thread transaction.

The teardown contract must classify each cleanup phase by whether it can enter
the VM, release managed values, or execute callbacks; otherwise moving
registration earlier or making entry checked can create a use-after-unregister
path. This is now a confirmed ordering defect with a defined source path, not a
claim that every cleanup callback enters the VM. The complete callback and
resource ledger remains to be closed before implementation.

**Design decision:** owner identity belongs to the per-VM runtime context and
has one authoritative lifecycle. VM creation binds the context to its owner;
all public embedding entry points validate that context before accepting raw
or handle values; internal interpreter/JIT/runtime calls use the already
established context and do not consult a process-global VM-to-thread registry.
Create and bind that context before the first managed allocation or VM entry;
failure to create the mandatory owner context must fail VM creation. Task
execution state may remain optional, but `VjVMTaskRuntime` must consume the
authoritative context identity instead of maintaining a second thread owner.
Keep owner checks at public/foreign entry boundaries and private entry-scope
validation; do not add a locked owner lookup to bytecode operations.
Worker threads may operate on native-owned request/IO buffers, but must post
completion records to the VM owner before touching VJ values or heap state.
Any supported VM migration between threads must be an explicit quiescent
ownership-transfer operation that updates the same context; implicit owner
rebinding through TLS is forbidden. Public entry returns a typed failure on a
wrong-thread call; private native-entry scope misuse is a fail-fast invariant
violation. The exact C++ spelling belongs in the next-major embedding contract,
but the two failure behaviors are architectural requirements.

This boundary follows two complementary mature-runtime mechanisms, without
copying either runtime wholesale. Node-API specifies that addon threads other
than the JavaScript thread must not use `napi_env`, `napi_value`, or
`napi_ref`; they queue data through a thread-safe function so the callback runs
on the JavaScript thread. Its finalizer also runs there and is the place to
join workers before teardown completes. VJ already has the same essential
worker-to-owner completion shape for DB work, so teardown must preserve and
close that queue before destroying VM state. Lua instead makes the state
explicit: API operations take a `lua_State*`, and independent states own their
runtime data. This supports VJ's removal of ambient TLS as a host-facing
context mechanism, but Lua's manual does not establish that concurrent calls
on one state are safe. Sources: [Node-API thread-safe functions](https://nodejs.org/api/n-api.html#asynchronous-thread-safe-function-calls),
[Lua 5.4 Reference Manual](https://www.lua.org/manual/5.4/manual.html).

Synchronous VM destruction is owner-thread-affine. The supported embedding
API must return a typed result when called from the wrong thread and leave the
VM fully alive and requestable; it must never partially tear down the VM. A
foreign thread may request shutdown through an explicit owner-executor command,
but it may not destroy the VM or wait synchronously for an owner that is not
servicing that executor. `VmGuard` and other owning RAII wrappers must preserve
the same thread affinity, so moving a wrapper does not silently migrate the VM.
This replaces the current unreportable `void` failure contract in the
next-major API. The source migration audit must identify any retained legacy
entry point and give it one deterministic fail-fast behavior rather than a
second teardown path. An explicit `close()` operation on an owning wrapper
returns the typed result; its destructor must run on the owner thread and fail
fast if that invariant is violated, because a destructor cannot safely report
failure or silently abandon a still-live VM.

The migration and verification order is fixed: establish the mandatory owner
context during VM allocation; make task runtime and the UV realm borrow that
identity; make destroy/shutdown an owner-thread operation with an explicit
request/acknowledgement path for foreign callers; drain and settle all owner
completions while the context is still valid; then destroy VM-owned runtimes,
the heap, and finally invalidate the context. Validate every public VM ingress
after that lifecycle is established. Tests must cover bootstrap allocation,
task-runtime allocation failure, nested entry/leave, wrong-thread entry and
destroy, pending DB completion during teardown, completion drain ordering,
quiescent shutdown, multiple VMs, and worker completion. This order avoids
using the task subsystem as an accidental source of core VM ownership.

This decision does **not** authorize removing object-membership checks yet.
Before doing so, enumerate every public API that can receive a raw `VjValue`,
prove the common boundary rejects foreign-thread and cross-VM use, and test
worker completion, reentrant callbacks, shutdown, and multiple VMs. A direct
owner-context check may still have a boundary cost; it must be measured, and
it replaces a global lookup only at API entry rather than adding a check to
each bytecode operation. The native standalone runtime also needs an explicit
context/handle ownership contract; its request-local boxed sets, global
dynamic-handle tables, and process-lifetime boxed-object vector are not
interchangeable with VM heap membership.

### Root and ownership audit: facts established, closure still open

The source trace rules out treating “one owner context per VM” as a sufficient
fix by itself. The current ownership graph crosses three storage domains:

| Domain | Established source behavior | Architectural consequence |
|---|---|---|
| VM-managed heap and roots | `allocate_object()` chooses an owner through thread-local `current_vm` and links VM objects into that owner's heap. `vj_vm_collect_garbage()` marks VM caches; the physical value-stack range with validated precise-JIT-root exclusions; call-frame closures and return roots; baseline virtual/JIT roots; open upvalues; globals; returned host-call roots; task Future/parked roots; module constants and functions; baseline call-site and runtime-feedback targets; net, collection, event-loop and promise roots; and pending exception values. The object marker follows managed fields and function-embedded Mid-tier roots. | A trusted internal value needs known VM provenance and a root/lifetime guarantee at every explicit VM collection point. Allocation ownership alone proves neither. Root categories are broad and specific; migration must preserve each rule rather than replace them with a generic “stack is rooted” assumption. |
| VM-external async roots | `src/runtime/js_promise.cpp` stores promise records, pending reaction jobs, and rejection-handler bits in process-global maps/sets. The root visitor filters records and jobs by `owner_vm`, but the containers themselves are process-global. VM task results and parked values have a separate `VjVMTaskRuntime` visitor. | Moving VM root ownership into a context requires migrating these registries and their synchronization/lifecycle protocol; filtering a global registry by VM is not equivalent to VM-local ownership. Promise roots and task roots are distinct protocols and both need explicit migration. |
| Native runtime | `src/runtime/vj_native_runtime.cpp` keeps separate native object/handle registries and async/returned-value root vectors. Native value classification and lifetime checks do not share the VM heap's owner contract. | Native-produced values must be either imported as checked typed handles or moved under the same managed heap contract. A shared tag layout alone cannot make them VM values. |

There are also two independently maintained notions of VM thread ownership.
`src/vm/vm_context.cpp` keeps a mutex-protected process-global
`VjVM* -> std::thread::id` map. `vj_vm_native_enter_impl()` only swaps TLS
`current_vm`; it does not validate the registered owner. Separately,
`VjVMTaskRuntime` records an owner thread used by selected task operations.
This is an inconsistency in enforcement, not just a hot-path data-structure
choice. Heap allocation derives its owner from TLS, so entering a VM from a
foreign thread can reach owner-local heap mutation before the task-specific
checks apply.

The repository also contains a standalone `GC` API whose allocator calls
`gc_maybe_collect_impl()` or a full collection before allocating. That is a
separate collector and is **not** evidence that `allocate_object()` in the VM
heap collects at each allocation. The VM collector has its own explicit
collection entry and root traversal. The source audit established two trigger
forms: the interpreter polls periodically and calls
`vj_vm_maybe_collect_garbage()`, while baseline/Mid-tier and runtime helpers
place additional calls before operations whose operands must survive. The
threshold check itself collects only when the VM's allocated-byte counter has
reached `gc_next_threshold`. Observed helper families include object/array
construction, sequence operations, string concatenation, JSON wrapping, DB
materialization, and typed-object construction. This explicit protocol is
different from an allocation hook that can collect at any allocation site.

### Explicit VM collection safepoints: first-pass caller classification

The current source has a finite set of explicit VM collection sites. This
first-pass inventory records each call-site family and its claimed root
domain. It does not certify all generated root maps or callback transitions.

| Site family | Managed values in native locals or arguments | Root source at collection | Finding |
|---|---|---|---|
| Interpreter periodic poll (`src/vm/interpreter.cpp`) | Current instruction values remain in interpreter state. | VM value stack, call frames, globals, and registered root visitors. | Root domain is explicit; tier transitions and reentrant frames still need coverage. |
| Baseline object, dynamic-object, array construction, and loop safepoint (`src/vm/baseline_compiler.cpp`) | Array size is not popped until after the poll; object constructors carry module/type indices, not managed values. | Baseline frame slots and published precise JIT roots; physical slots are omitted only for validated authoritative windows. | Source ordering preserves the array operand. Root-map producers and fallback transitions remain open. |
| Managed sequence append/flatten (`src/vm/managed_sequence_ops.hpp`) | `collection` and `value` are copied into C++ arguments. | Caller interpreter slots or published JIT roots, per the helper precondition. | The helper documents this precondition; each caller still needs a producer-to-root match. |
| Mid-tier JSON key materialization and string addition (`src/vm/mid_tier_compiler.cpp`) | Source/key and addition operands cross the poll as C++ arguments. | Both x86-64 and AArch64 emitters publish roots before the helper call; JSON key materialization explicitly includes `source`, while addition publishes the frame roots. | Call edge and root publication agree for the inspected emitters. The post-call slot reload remains part of the relocation contract. |
| Mid-tier object/array construction (`src/vm/mid_tier_compiler.cpp`) | Array size is a native argument; object construction has no managed input. | Both x86-64 and AArch64 emitters publish the live frame roots before construction; `array_new` keeps the size spill in that root set. | The inspected producers cover the helper inputs. Root-window normalization and architecture-specific stress coverage remain separate checks. |
| Typed database row growth (`src/vm/vm.cpp`) | `collection` and a cached `VjArray*` remain live across the poll. | The x86-64 and AArch64 Mid-tier emitters publish frame roots; interpreter/baseline callers retain their source collection slot. The current heap is non-moving. | Mid-tier producer is confirmed. Each interpreter/baseline caller must still be matched to its authoritative slot. |
| Mid-tier recovery of virtual DB parameter arrays (`src/vm/vm.cpp`) | `first` and `second` are copies; a native vector caches materialized arrays. | Recovered `machine->slots` are published as the VM stack before recovery; source values remain there, and each materialized array is stored in its recovered slot before a later poll. | Safe only while this ordering and the non-moving heap hold; the native cache is not an independent root. |
| Mid-tier recovery of virtual typed objects (`src/vm/vm.cpp`) | Field values and the object pointer are native temporaries. | Each field and the new object are pushed to the VM stack before collection; after collection the object pointer is reloaded from the stack slot. | Both allocation points have explicit roots; descriptor root-index producers still require generated-map validation. |
| Optimized JSON wrapper construction (`src/vm/vm_stdlib_json.cpp`) | Key/value arrays or scalar fields are native arguments. | The x86-64 and AArch64 emitters publish explicit key/value root lists and scalar-kind metadata before entering the helper. | Producer and helper contract agree for the inspected emitters; allocation failure and deoptimization replay still require execution coverage. |
| Typed DB fallback argument-array construction (`src/vm/vm_stdlib_db.cpp`) | Original DB arguments are native callback inputs. | The Mid-tier emitter publishes the fallback array and its four source values before helper entry. The baseline lowering's exact fallback slot window remains to be matched. | Mid-tier source publication is explicit. Replay behavior and fallback error paths still require focused execution coverage. |
| Application lifecycle diagnostic collection (`src/runtime/application_runner.cpp`) | No ad hoc managed value is held at the diagnostic call site. | The VM's normal roots and registered providers. | Not a hot-path trigger; it still exposes root-provider ownership defects. |

This inventory accounts for the source's current `vj_vm_maybe_collect_garbage()`
call-site families and explicit application lifecycle collections. It does not
close Phase 0: baseline/Mid-tier code generation must be matched to each
published root window, and native callback, worker-completion, Promise,
event-loop, typed-collection, and network-error providers still need owner and
teardown proofs. A collection entry that scans a process-global provider can
violate VM isolation even when compiler safepoint operands are rooted.

That distinction narrows, but does not close, the safety question. Some
helpers document that their operands remain in interpreter slots or published
JIT roots; others need call-site inspection. Arbitrary C++ locals,
callback arguments, worker-completion records, and native values are not
automatically visible merely because the VM marker walks its own stack and
registered roots. The exhaustive audit must enumerate each explicit
collection call, establish which roots are authoritative there, and verify
that later managed allocations cannot collect outside that published
protocol. Values that cross a collection point need an explicit root, pin, or
owner-managed activation rule.

**Design conclusion:** the root cause is not simply “a mutex is slow” or “the
tag encoding needs another bit.” VJ has no single, enforceable provenance and
lifetime boundary spanning VM heap values, public embedding inputs, async
registries, native runtime objects, and foreign-thread completions. The
measured membership check is a symptom of using a global identity/liveness
oracle to bridge those domains. The durable design must assign every value
one owner domain and every retaining location one explicit root/transfer rule;
only then can internal classification avoid global membership work without
weakening stale/forged-value rejection.

**Still unproven:** this source trace is not the exhaustive root ledger. It
does not yet enumerate every VM collection trigger and the exact live value
window at that trigger, every C++ temporary across those windows, every native
callback/returned-root release path, every generated-code live-register map
producer, or every public mutation surface. Nor does it prove that the current
root visitors are complete under reentrancy, worker completion, multiple VMs,
and shutdown. These are explicit Phase 0 closure criteria, not assumptions
to carry into implementation.

### Root-provider matrix from the current collection path

The VM collection entry calls all root providers synchronously on the
collecting thread. The current provider contracts are not uniform: some are
VM-owned, some are process-global but filtered by VM, and some have no VM
identity in the visitor interface. This is the concrete architectural seam
that a runtime-context redesign must resolve.

| Root provider | Current storage and owner signal | Collection behavior | Audit status / design consequence |
|---|---|---|---|
| Interpreter value stack and call frames | `VjVM` stack and frame chain | Scans physical stack ranges, skips only validated disjoint precise-JIT windows, marks active closures and frame return roots, then scans published baseline virtual/JIT roots. | Mechanism is explicit. Still audit every producer of `jit_roots_authoritative`, root maps, and frame overlap/deoptimization transitions; collection correctness depends on those exact state transitions. |
| VM globals, returned values, caches, exceptions | Stored directly on `VjVM` | Marks global names/cells, host-call returned roots, string/JSON/DB caches, module constants/functions, baseline call-site targets, runtime feedback targets, and exception payloads. | VM identity is explicit. Confirm every mutation/removal path and that all current/parked callback values transition through these registries correctly. |
| Task Future and parked activation values | `VjVMTaskRuntime`; guarded by its mutex and VM/detached state | Copies future-result bits and live task-call pointers while locked, then marks future values and each suspended call's `parked_values`. | Owner and suspended-value representation are explicit. Root visitation allocates/copies temporary native vectors during collection; measure this cost separately, and audit concurrent mutation/lifetime of copied call pointers. |
| Promise records and reaction jobs | Process-global `promises`, `pending_reaction_jobs`, and rejection-handler tables; promise/job records carry `owner_vm`. | `vj_stdlib_promise_mark_roots(vm, ...)` passes the VM identity into the runtime root visitor, which filters records/jobs for that VM. The underlying global maps are still traversed. | VM filtering exists, but ownership and synchronization remain process-global. The eventual context should own the registry or provide an explicit owner-indexed root set; measure global traversal cost before attributing performance. |
| Event-loop callback jobs | Thread-local `g_pending_vm_callback_jobs`; each job stores `VjVM* vm` and a callable. | The root visitor now receives the collecting VM and marks only jobs whose `job->vm` matches. A two-VM regression proves the previous visitor marked VM A's callback while VM B collected; the owner filter prevents that mark. | Cross-VM mark isolation is fixed and regression-tested. The thread-local registry still scans jobs for other VMs, so pending-job count can affect GC root-visit time; measure only if profiles show material cost. Verify pending timer cancellation/discard and owner teardown separately from the mark-isolation test. |
| Typed maps/sets | Static process-wide `vj_typed_maps[]` and `vj_typed_sets[]` tables with global slot-generation arrays | `vj_stdlib_collections_mark_roots(mark_value)` scans every occupied entry and has no VM argument or owner filter. Handles encode kind/slot/generation, but this registry does not record a VM owner. | These are not merely unclassified roots: the source has no VM identity to filter by. A source-level lifetime gap is also established below. Move the slot tables into the runtime context and bind handle resolution and contained-value roots to that owner unless process-wide cross-VM sharing is an explicit, safe language contract. |
| Network middleware error payloads | Process-level `g_middleware_errors`, protected by the request-state mutex and keyed by server ID plus connection ID | The plugin root callback marks every typed `details` value; it receives no VM identity and does not filter records by VM. Its key contains no runtime/VM identity. | Same unresolved owner-domain issue as event-loop/collections. Prove server/connection identifiers cannot alias across VMs or redesign the key/store ownership; establish what stop, completion, and shutdown clear. |
| Runtime feedback and baseline call-site roots | VM runtime-profile manager, function metadata, and loaded-module caches | Visitors enumerate callable identities retained by current and pending feedback and compiled call sites. | The collection path supplies VM-owned managers/modules; verify every cloned, pending, restored, and retired profile lifetime against module/code reclamation. |
| Standalone scheduler API | Separate `VjScheduler` API | `scheduler_mark_roots_impl()` currently ignores its scheduler and contains only a placeholder comment; it is not the VM task-root visitor used by `vj_vm_collect_garbage()`. | Do not count this as implemented VM root coverage. Decide whether the standalone scheduler is supported and requires a real root contract, or retire it through its owning API decision. |

The matrix changes the architecture decision in one important way: a single
VM-owned context must also own or explicitly partition every root provider.
Today some collection providers receive raw `mark_value` callbacks without
the collecting VM, while other providers partially filter a global table. A redesigned root interface should
make the owner context an explicit parameter and require each provider to
return roots belonging to that context. A provider without owner identity
must be classified as genuinely process-wide native state or migrated; it
cannot silently contribute arbitrary VJ heap pointers to every VM collection.

### Typed-collection stale-value path

The typed map path establishes a concrete lifecycle mismatch in the current
source:

1. `native_typed_map_new()` in `src/vm/vm_stdlib_collections.cpp` selects a
   slot in the static process-wide
   `vj_typed_maps[]` table. Its integer handle contains collection kind, slot,
   and generation; neither the table entry nor the handle records the creating
   VM.
2. `vj_typed_map_set` stores key/value `VjValue` words in `VjMapEntry`.
   `vj_map_get` returns the stored word unchanged; it does not validate or
   transfer the value to a VM owner.
3. `vj_vm_destroy()` calls `vj_gc_free_objects_owned_by_impl(vm)` and destroys
   that VM's heap, but does not free or invalidate the global typed map/set
   slots. The collection module has explicit map/set `free` operations, but
   VM destruction does not invoke them.
4. A later VM can resolve the still-live handle because resolution checks only
   its global slot/generation. The map can then return a value word that was
   owned by the destroyed VM.

This proves that a raw value retained in a global typed collection can outlive
the heap that owned it and can be returned through another VM's execution
context. It is a stale-value boundary, not just a possible extra root scan.
The source trace does not yet establish which existing consumer will
dereference the stale result or whether all such uses fail safely, so it does
not claim a reproduced crash. Correctness design must nevertheless remove
the invalid state: make typed collection slots VM-owned and invalidate them
before heap teardown, and store only values whose lifetime belongs to that
VM; any cross-VM transfer must use an explicit checked export/import contract.
Requiring callers to remember `free()` is insufficient while the API cannot
identify the owner VM or invalidate its handles on VM destruction.

The required correctness fixture is a two-VM lifecycle test: create a typed
map and set in VM A, store an A-owned object as keys and values, destroy A
without manually freeing those VM-scoped handles, then create VM B and force
collection/allocation reuse. Every route that could resolve or export the old
entries (`get`, `keys`, `values`, `entries`, set enumeration, and direct handle
resolution) must reject the stale owner identity without dereferencing or
retaining any A-owned value; B's own collection entries must remain intact.
Repeat destruction while Promise, callback, and task roots are pending to
verify teardown ordering. This test is required before removing generic
membership validation from any consumer of these values.

**Reachability and coverage audit (2026-09-25):** this path is reachable from
ordinary VJ source: `stdlib/std/collections.vj` exports `typedMapNew`,
`typedMapSet`, `typedMapGet`, `typedMapKeys`, `typedMapValues`,
`typedMapEntries`, and corresponding typed-set operations as wrappers around
the VM natives. The integer handle can therefore be retained by a host and
passed to a later VM, or passed directly to another VM's VJ code. The existing
`tests/misc/testTypedCollectionsVjValueContract.vj` proves same-VM collection
values survive collection and exercises ordinary map/set behavior; related
negative fixtures cover explicit-free use-after-free. The inspected test set
contains no two-VM destroy-and-reuse case. The embedding lifecycle contract
requires the host to destroy each VM exactly once, but does not assign typed
collection handles a cross-VM lifetime or ownership rule. Thus the gap is in
the collection API/runtime contract, not evidence that callers violated an
existing VM-destruction rule. The two-VM fixture above is a missing regression
test, not a test already run or a reproduced crash.

The GC boundary makes the shared registry a wider architectural defect. Each
VM's mark phase calls `vj_stdlib_collections_mark_roots(vm_mark_value)`, but
the visitor has no VM parameter and scans every process-global typed map and
set. `vm_mark_object()` writes the object's shared `is_marked` bit, while the
collector sweeps only the current VM's heap. Therefore a collection created by
VM A is visited during VM B's mark phase, and an A-owned object in that
collection can have its mark bit changed by B's collector. This is a source
provenance finding; it does not establish a particular observed collection
corruption or crash. It proves that root ownership is not partitioned by VM
and that the current root visitor cannot express the required isolation.

This source finding contradicts older planning statements that typed
collection slots are swept at VM destruction (including
`docs/plan/vj-language-long-lived-retention-audit-2026-07-30.md` and
`docs/plan/vj-language-resource-gc-abandoned-cleanup-2026-07-30.md`). Those
statements are not implementation evidence: the inspected destroy path has no
typed-collection cleanup call, and the collection module exposes no VM-scoped
teardown entry point. They must be corrected when this design is accepted;
implementation and regression evidence take precedence over the stale plan
claims.

### Collection ownership design constraints

The correction is at the value-ownership boundary, not an added owner check in
one resolver. Every Map/Set object, contained managed value, root edge, and
teardown action belongs to exactly one VM identity. GC for VM B must never
enumerate or mark objects owned by VM A. VM destruction reclaims the collection
and backing storage through the owner heap; no process-global root walk or
integer-handle invalidation participates. Explicit `typedMapFree` and
`typedSetFree` are retired with the integer API because collections are managed
data, not external resources. Safe VM destruction never depends on caller
remembering to free one.

An owner-aware VM-local integer-handle store was considered and rejected as the
canonical VJ representation. It would repair teardown only if the handle also
encoded VM identity, and would still preserve a resource-ID API for ordinary
managed data. The already available generic Map/Set semantic types and VJ's GC
object model make first-class managed values the smaller coherent architecture.
Native code may use an explicit scoped/persistent host handle at a real trust
boundary, but that host handle is not the VJ collection representation.

### Cross-language comparison and architecture decision

The relevant mature-runtime mechanism is that a collection is a value in the
owning runtime's object graph, rather than a process-global integer slot which
stores raw managed values. Lua tables are first-class references and a common
container for heterogeneous values; Go maps are initialized reference-bearing
runtime values whose contained pointers are visible to the collector; Rust
`HashMap<K,V>` owns its entries under Rust's type and lifetime system; Swift
`Dictionary<Key,Value>` is a generic standard collection with value semantics
and copy-on-write. These designs differ in equality, mutation, and ownership,
but none require an unqualified integer ID to keep managed values alive across
unrelated VM heaps ([Lua 5.4 manual](https://www.lua.org/manual/5.4/manual.html),
[Go GC guide](https://go.dev/doc/gc-guide), [Rust `HashMap`](https://doc.rust-lang.org/std/collections/struct.HashMap.html),
[Swift collection types](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/collectiontypes/),
[Swift value types](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/classesandstructures/)).

VJ should not copy Swift copy-on-write or Rust's static ownership semantics:
VJ is a gradual, GC-managed language and its existing map/set operations are
mutable. The shared mechanism that fits VJ is the Lua/Go-style one: Map and Set
are ordinary first-class managed values, and their entries are traced from the
owning VM's heap. This is also consistent with VJ's already-registered generic
semantic types `Map<K,V>` and `Set<T>`. Returning an integer from
`typedMapNew`/`typedSetNew` while those types exist separately is the design
mismatch; deleting the external handle registry is a better root fix than
adding VM identity fields to that registry.

**Architecture decision for the next implementation design:** migrate the
canonical VJ `Map<K,V>` and `Set<T>` runtime values to first-class
VM-managed objects. Each object has a distinct runtime tag and owner heap;
map keys/values and set elements are visited by that object's GC trace rule;
backing storage is accounted to and released with the owning managed object.
The ordinary checked host-value ingress must reject a Map/Set from another VM,
as it does for other foreign managed values. VJ source cannot turn a copied
integer into a collection capability, and VM destruction reclaims unreachable
collections by destroying the heap after stopping their owner runtime.

The two-VM failure regression remains mandatory, but its expected observations
change with this architecture: a VJ Map/Set value from A cannot be passed as a
live value into B; checked host ingress rejects it, and destroying A releases
the collection and its backing storage. The test must independently verify
that no B GC mark/sweep visits or mutates A objects, that explicit collection
operations preserve insertion/order/equality semantics, and that failed
cross-VM ingress leaves B usable. Pending Promise/callback/task teardown is a
separate ordering dimension and must not be mixed into the minimal collection
ownership regression.

This is a breaking correction to the current `std.collections` integer-handle
surface, not a compatibility layer proposal. The implementation design must
specify the canonical generic API (construction, lookup with missing-versus-
null semantics, mutation, iteration, and removal), then delete integer
typed-map/set constructors and free operations once all canonical callers and
fixtures migrate. The low-level C `VjMap`/`VjSet` utility also needs an explicit
ownership split: standalone C containers must retain their documented manual
free behavior, while language-visible collections must use the VM heap and
tracer. Avoid silently making every C utility allocation GC-managed merely
because a VM happens to be current on the thread.

One implementation constraint needs focused investigation before code changes:
`VjMap` and `VjSet` already embed `VjObj`, but their constructors allocate with
`vj_heap_alloc`, label the header `VJ_OBJ_OBJECT`, and are not registered in a
VM heap. The GC's `VJ_OBJ_OBJECT` tracer interprets the payload as `VjObject`,
so registering these structs as-is would read the wrong layout. The design
must add distinct managed Map/Set object tags and trace/destruction routines,
or replace the overlapping structures with one storage representation whose
allocator and owner are explicit. This is a representation constraint, not a
reason to keep the process-global handle architecture.

### Type-system and public-API evidence

The existing language can express generic functions (`stdlib/std/array.vj`
uses `func name<T>(...)`) and tagged `Option<T>` / `Result<T,E>` enums already
exist in `stdlib/std/result.vj`. The semantic analyzer registers generic
`Map<K,V>` and `Set<T>` type names, but its typed-collection builtins still
declare `_typed_map_new` and `_typed_set_new` as returning `int`; public
`stdlib/std/collections.vj` exposes those as `typedMapNew() -> int` and
`typedSetNew() -> int`. Thus type syntax and generic-function syntax exist,
while the runtime collection values are not connected to those types. The
language does not need another wrapper type around an integer; the owning
compiler/runtime contract must connect generic signatures to managed object
values.

There is also a concrete key-domain contradiction to close. Runtime
`typed_collection_key_is_supported()` accepts `int`, `bool`, and `string`,
while the semantic built-in `Hashable` constraint currently accepts only
`int` and `string`. The older collection semantics contract describes the
runtime's three-value set as supported. The new generic API must choose one
Hashable definition and make type checking, VM key admission, hashing, and
native execution agree. Since `bool` already has a stable value hash and is
accepted by the product Map/Set implementation, the migration proposal is to
add `bool` to the built-in `Hashable` primitive set, then express map keys and
set elements as constrained type parameters. Aggregate/object keys remain
rejected unless a separate equality/hash contract is designed; pointer hashing
alone is not sufficient.

The standard-library rules require `Option<T>` for ordinary absence and
forbid failure sentinels. Therefore the canonical lookup/removal contract
should distinguish an absent key from a present `null` value with
`Option<V>`—`None` versus `Some(null)`—and should not keep `typedMapHas` plus
nullable `typedMapGet` as two equal ways to establish presence. The exact
generic API spelling, insertion return shape, ordered iteration abstraction,
entry item type, and JSON conversion surface remain implementation-design
items. They must be resolved before the old integer API can be removed; the
current `[[any]]` pair-array contract is evidence of old behavior, not an
automatic constraint on the new type-safe interface.

The migration crosses a second, independent implementation. The VM lane
stores collections in `src/vm/vm_stdlib_collections.cpp` as process-global
`VjMap*` / `VjSet*` arrays and marks them through the global root visitor. The
native lane separately stores `NativeTypedMap` / `NativeTypedSet` vectors in
static process-global arrays in `src/runtime/vj_native_typed_collections.cpp`;
their values use native dynamic-value retain/release bookkeeping, and the
registry is not keyed by a VM or runtime context. These are distinct storage,
ownership, lookup, and tracing implementations behind one VJ API. The native
registry's `atexit` cleanup registration is process cleanup, not per-VM
isolation. Replacing only the VM implementation would leave cross-lane semantic
and ownership divergence intact.

Therefore the migration's architectural scope is explicit: one managed Map/Set
value contract and one collection semantic implementation must serve
interpreter, baseline/Mid-tier/JIT, and native execution. Native generated code
must pass the same internal managed value or marshal through the checked owner
boundary; it must not retain a second process-global collection store. The
low-level C collection API may remain a separate manual-ownership utility only
if its ABI and consumers are inventoried and it shares the collection
algorithms without sharing VJ heap lifetime implicitly.

### Managed collection mechanism research (2026-09-26)

The implementation choice is grounded in mature runtime mechanisms, not in a
generic preference for objects:

| Runtime | Relevant source mechanism | Transferable property | Cost or constraint for VJ |
|---|---|---|---|
| Lua 5.4 | `luaH_new()` allocates a `LUA_VTABLE` through `luaC_newobj()`; `traversetable()` dispatches to strong, weak-value, weak-key, or all-weak traversal; strong traversal visits the array part and occupied hash nodes, marking keys and values. | A table has an ordinary managed identity, a type-specific tracer, and a collector-defined reachability rule. Mutations participate in the collector barrier protocol. | VJ currently has no weak collection semantics or incremental write barrier contract for these values. Start with strong tracing only; do not expose weak keys/values until the collector can prove their semantics. Preserve VJ insertion-order behavior separately from Lua's internal table traversal order. |
| Go runtime | `internal/runtime/maps.Map` owns its directory/table representation, while the GC treats map storage as ordinary pointer-bearing heap data; Go's GC guide explicitly lists map values among values whose contained pointers are traced. | The language-level collection is a normal runtime value; the backing representation and type layout determine tracing. | Go maps do not provide VJ's required deterministic insertion-order iteration. Its directory/group layout and runtime/compiler ABI coupling are not directly reusable. |

For VJ, the selected boundary is therefore one `Map<K,V>` / `Set<T>` managed
object allocated by the owning VM, with strong tracing of occupied keys and
values/elements and owner-heap reclamation. The current insertion-order index
remains part of observable semantics; hash-table slot order is not an
iteration contract. A standalone C `VjMap`/`VjSet` remains explicitly
manually owned and must not become GC-managed implicitly because a VM happens
to be current on the thread.

The existing `VjMap` and `VjSet` structs already contain `VjObj` headers and
insertion-order arrays, but their public constructors use manual allocation,
label the header `VJ_OBJ_OBJECT`, and their backing buffers are separately
allocated. The object tracer treats `VJ_OBJ_OBJECT` as `VjObject`; reusing these
structs by merely changing the allocation call or registering their pointers
would be an invalid layout cast. Before implementation, factor the hash/order
storage operations from the manual-ownership wrapper, or define distinct
managed collection layouts with explicit backing allocator/destructor hooks.
Whichever option is selected must keep one algorithmic implementation for the
standalone C and VM-managed paths; copying the table algorithm into a second
runtime implementation is rejected.

The current proof set identifies root providers that remain in the ownership
migration. `VmCallbackJob` records its `VjVM*`; the visitor now receives the
collecting VM and filters by that identity. The regression exercises the real
`_next_tick` enqueue path and forces VM B collection while VM A's callback is
pending. Removing the owner filter makes that test fail on VM A's callable
mark bit; restoring the filter makes it pass. `event_loop_release_vm_impl()`
drains the runtime event-loop queues for the VM, while timer and immediate
callback cleanup also depends on task/libuv discard ordering; this lifecycle
dimension remains separate from the mark-isolation regression. Network
middleware error records remain process-global and their root callback takes
no VM; records are keyed by server/connection IDs and cleared by the
process-level stop-all path. Trace their producer, owner, cancellation, and
destruction ordering before redesign; do not combine them with collection API
migration into one opaque patch.

Research sources: [Lua 5.4 table allocation and operations](https://github.com/lua/lua/blob/master/ltable.c), [Lua 5.4 GC traversal](https://github.com/lua/lua/blob/master/lgc.c), [Go runtime map implementation](https://go.dev/src/internal/runtime/maps/map.go), and [Go GC guide](https://go.dev/doc/gc-guide). Lua provides the clearest evidence for type-dispatched collection tracing and mutation barriers; Go corroborates that map storage is ordinary pointer-bearing runtime memory. Neither source is evidence of VJ correctness or performance; VJ acceptance still requires its own cross-VM lifecycle tests and ordinary-path benchmarks.

### Collection migration invariants and acceptance

The implementation design is complete only when it specifies and tests these
invariants:

1. A Map/Set object is allocated on exactly one VM heap and carries the distinct
   runtime tag expected by all predicates, equality, stringification,
   serialization, stack maps, GC tracing, and generated code. It is never
   accepted as a generic record by the `VJ_OBJ_OBJECT` layout path.
2. Map keys and values, Set elements, backing-table capacity, and insertion
   order are owned, accounted, and released by that same object. A managed slot
   is traced by the owner VM only; no process-global registry is a hidden root
   source.
3. All construction and mutation routes—including native stubs, generic
   builtins, baseline/Mid-tier helpers, interpreter operations, host imports,
   async captures, and startup-image restore—preserve the same representation
   and ownership. Foreign-VM values fail at checked ingress before a field or
   tag-dependent payload is dereferenced.
4. Mutation semantics retained from the old product contract are explicit:
   insertion order is stable; replacement does not reorder; delete/reinsert
   appends; equality ignores iteration order; Map distinguishes absent from
   present-null; Map iteration yields keys and Set iteration yields values;
   structural mutation invalidates active iterators; and the sealed HashKey
   domain has identical static/runtime admission. Explicit key/value/entry
   enumeration produces ordered snapshots.
5. Managed collection creation has no manual `free()` requirement. Unreachable
   values become collectible under the VM's existing collector; destroying a
   VM releases all its collections and backing storage. Any future deterministic
   capacity release is an operation on a still-valid Map/Set value, not
   invalidation of an integer capability.
6. The low-level C utility API retains explicit allocation/free semantics
   unless its public contract is deliberately versioned. It must not be
   accidentally routed through the current VM merely because an API call occurs
   on a VM owner thread.

Required correctness evidence includes same-VM Map/Set mutation, all supported
key/value types, null/absence, insertion ordering, equality, snapshots or
iteration, JSON conversion, GC retention and reclamation, failed allocation,
cross-VM rejection, VM destruction/recreation, and VM/native parity using the
same VJ source fixture. Root tracing must prove that B's collector does not
mark, retain, sweep, or mutate an A-owned object. The regression must cover
ordinary VJ and native-tier execution, not only direct C helper calls. No
performance credit is assigned to this correctness migration; after
correctness, profile the ordinary request workload before claiming any impact
on the Node gap.

### Canonical VJ collection API and storage boundary

The language-visible surface is consolidated around the existing generic type
names. `std.collections` has one canonical value Map API and one canonical
value Set API; the redundant `typed*` prefix disappears once callers migrate.
The old string-only `map*` / `set*` integer registries and `vec*` integer
registry are removed from the VJ standard-library surface: string keys and
values use `Map<string,string>`, while vector use cases use `[T]` and
`std.array`. Existing low-level C++ collection utilities are inventoried and
kept as explicit manually allocated values at their own API boundary; they do
not imply that the old VJ handle facade remains supported.

The proposed canonical VJ operations are:

| Operation | Contract |
|---|---|
| `mapNew<K: HashKey, V>()` | `Result<Map<K,V>, CollectionError>`; create an empty managed map or report allocation failure. |
| `mapGet(map, key)` | `Option<V>`; absent is `None`, present-null is `Some(null)`. |
| `mapSet(map, key, value)` | `Result<Option<V>, CollectionError>`; `None` means inserted, `Some(oldValue)` means replaced. Failed growth leaves logical contents unchanged. |
| `mapHas(map, key)` | `bool`; presence query without constructing a copied value collection. |
| `mapRemove(map, key)` | `Option<V>`; return the removed value, or `None` when absent. |
| `mapLen(map)` / `mapIsEmpty(map)` / `mapClear(map)` | Direct metadata or mutation operations; no integer sentinel or explicit `free`. |
| `mapKeys(map)` / `mapValues(map)` | `Result<[K], CollectionError>` / `Result<[V], CollectionError>`; ordered snapshots. |
| `mapEntries(map)` | `Result<[MapEntry<K,V>], CollectionError>`; ordered snapshot with a generic `MapEntry<K,V>` value, not `[[any]]`. |
| `mapEqual(left, right)` | `bool`; content equality, independent of insertion order. |
| `setNew<T: HashKey>()` | `Result<Set<T>, CollectionError>`; create an empty managed set. |
| `setAdd(set, value)` | `Result<bool, CollectionError>`; `true` when inserted and `false` for a duplicate. Allocation failure is an `Err`, never conflated with duplicate. |
| `setHas(set, value)` / `setRemove(set, value)` | `bool`; membership or whether a present element was removed. |
| `setLen(set)` / `setIsEmpty(set)` / `setClear(set)` | Direct metadata or mutation operations; no integer sentinel or explicit `free`. |
| `setValues(set)` | `Result<[T], CollectionError>`; ordered snapshot. |
| `setEqual(left, right)` | `bool`; content equality, independent of insertion order. |

`CollectionError` has explicit `OutOfMemory`, `CapacityOverflow`, and
`IteratorInvalidated` cases. The type system registers `HashKey` as a sealed
built-in bound: concrete `K` / `T` must be `int`, `string`, or `bool`; user
code cannot claim the bound for an aggregate without a future, separately
designed hash/equality protocol. `Map<K,V>` and `Set<T>` enforce the same bound
at type construction and generic instantiation. `any` is the deliberate
gradual-typing escape and every insertion checks the runtime tag before hashing.
Constructors, insertion that may grow backing storage, and snapshot
materialization return `Result`; reads and removal represent ordinary absence
with `Option`. Generic keys/elements use a sealed compiler-recognized
`HashKey` constraint, not the currently extensible `Hashable` interface name.
`HashKey` admits only `int`, `string`, and `bool`; `any` values receive a
checked runtime admission test when they enter a collection. User-defined
aggregate keys/elements remain unsupported until VJ defines stable equality,
hashing, and mutation rules for them. This avoids promising custom-key
semantics that current `vj_value_hash` and native key-admission code do not
implement. Static constraint checking and runtime admission must share this
exact primitive set; no raw pointer hash is treated as proof of `HashKey`.

VJ `for-in` over a Map yields its keys in insertion order; over a Set it yields
its values in insertion order. The iterator retains its owner collection as a
normal GC edge and records the collection's structural version. A successful
insert, removal, or non-empty clear invalidates active iterators; replacing a
Map value and duplicate/no-op operations do not. The next iterator step after
invalidation raises `CollectionError::IteratorInvalidated`; it must never
silently skip or duplicate an entry. Explicit `mapEntries` / `mapKeys` /
`mapValues` / `setValues` return detached ordered snapshots. `mapEntries` uses
the public generic `MapEntry<K,V>` struct. Snapshot APIs report allocation
failure through `CollectionError`, and their outputs remain ordinary GC-managed
arrays/values.

Internally, iterator advancement must stop encoding failure and exhaustion in
one boolean. The shared VM/native step result is `Value(value)`, `Done`, or
`Error(CollectionError)`. The interpreter, baseline/Mid-tier generated paths,
and native execution translate `Error` into the same language exception at the
`for-in` boundary; `Done` alone terminates the loop. This change is part of
collection migration because fail-fast invalidation cannot be reliable while
the existing `bool vj_iterator_next(...)` conflates all non-value outcomes.
The structural version is owner-local, increments only for structural changes,
and must reject a version-overflow mutation before altering collection
contents, so a long-lived iterator can never become accidentally valid again
after an epoch wrap.

This surface intentionally retires same-purpose aliases: `mapSize` in favor
of `mapLen`, `typedMap*` in favor of `map*`, `typedSet*` in favor of `set*`,
and all VJ-facing `*Free` collection operations. A repository-wide caller
inventory is a migration gate; examples, tests, Express fixtures, tutorials,
and migration documentation must move to generic collections or arrays before
the old native registrations and wrappers are deleted. No new alias or
compatibility facade is added.

The algorithm owner is a shared data-only hash-storage core, not either of the
current runtime registries. VM-managed `VjManagedMap` / `VjManagedSet` wrappers
carry distinct `VJ_OBJ_MAP` / `VJ_OBJ_SET` tags and use an allocator bound to
their explicit VM owner. Standalone `VjMap` / `VjSet` C++ values keep their
current public layout and manual-free behavior, but adapt their fields to the
same internal non-owning storage view. The shared core operates on that view
and an explicit allocator/accounting policy; it owns no VM identity itself.
It implements open-addressed buckets, cached hashes, tombstones,
insertion-order slots, lookup, mutation, and equality once for VM and
native-tier execution. Managed storage allocation/reallocation updates the
owner's heap accounting; the GC trace visitor walks occupied keys and
values/elements, while destruction releases backing storage exactly once. This
avoids duplicate hash algorithms and accidental GC ownership of a standalone
C++ map.

Source complexity comparison: VM `VjMap` / `VjSet` use an open-addressed hash
table with average O(1) membership/update plus separate insertion-order
storage. Native `NativeTypedMap` / `NativeTypedSet` currently keep a vector and
linearly scan it for lookup and mutation, O(n) per operation. The architecture
must remove that implementation split. This complexity difference alone does
not establish a product performance impact; only the ordinary paired
application profile and benchmark can determine whether it materially
contributes to the Node gap.

### Migration and acceptance order

1. Implement the storage kernel with explicit allocator/accounting callbacks
   and verify it through the existing manual-allocation C++ API; keep its
   lookup, mutation result, equality, ordering, overflow, and failure semantics
   identical for both wrappers.
2. Add distinct managed Map/Set object tags, owner-explicit constructors,
   tracing, destruction, allocation accounting, and iterator mutation
   versions. Update every runtime tag switch, debug/type query, serializer,
   equality path, stack-map/root visitor, baseline/Mid-tier/native lowering,
   and startup-image rejection/encoding rule.
3. Connect generic `Map<K,V>` / `Set<T>` and generic stdlib function
   signatures to those runtime values. Add the sealed `HashKey` constraint,
   `CollectionError`, and `MapEntry` contracts; preserve absent-vs-null and
   error semantics across interpreter and native execution.
4. Migrate every VJ caller and fixture; replace vectors with `[T]`; remove
   integer typed-collection and string-collection registration/handle tables
   from both VM and native runtimes. The initial inventory includes
   `examples/tests/testCollections.vj`,
   `tests/express/testCollectionsBinaryStringRegression.vj`,
   `tests/misc/testStdCollectionsEffectPropagation.vj`,
   `tests/misc/testCollectionsPublicContract.vj`, collection fixtures under
   `tests/misc/`, and the examples in `docs/guides/TUTORIALS.md` and
   `docs/guides/migration-guide.md`; complete the repository-wide import and
   symbol census before deleting registrations. Retain standalone C++ utility
   APIs only under their explicit owner/free contract.
5. Run positive/negative type tests, map/set semantic and GC stress tests,
   cross-VM lifecycle tests, generic monomorphization tests, source-to-native
   parity tests, and the standard-library contract checks. Only then compare
   the ordinary `vj run` application against the matched Node control and
   re-profile; no microbenchmark supplies parity evidence.

Before step 1, confirm the C++ utility layout and exported symbol compatibility
requirements in the next-major versioning contract. If the public utility
layout cannot change, keep that wrapper's layout and adapt it to shared
data-only storage without changing its ownership contract; do not retain the
VJ integer registry as a compatibility route.

**Implementation checkpoint (2026-09-26):** `src/stdlib/collections.cpp`
now routes the existing `VjMap` and `VjSet` operations through the shared
internal open-addressed storage kernel in
`src/stdlib/collection_hash_core.hpp`. The kernel centralizes probing, growth,
insertion/update, tombstone reuse, deletion, clearing, and insertion-order
maintenance while retaining the public manually owned layouts. The dedicated
`zig build test-collections` command now runs through the complete runtime test
link graph instead of an incomplete partial VM/value/async composition. It
executes the existing public collection API suite (22/22) plus focused storage
checks for growth, lookup, update, deletion, tombstone reuse, insertion order,
clear, manual release, allocation-failure atomicity, and maximum-capacity
overflow (275/275 combined checks). The full C++20 runtime suite, including the
same collection coverage, passes 10,761/10,761. Step 1 is accepted for the
standalone manual-allocation C API; managed Map/Set and native-tier integration
remain later steps. No performance improvement is claimed.

### Explicit VM collection trigger inventory

`vj_vm_maybe_collect_garbage()` is a threshold gate over
`vm->bytes_allocated >= vm->gc_next_threshold`. The source audit found these
families of call sites; this list is a focused inventory, not yet a generated
proof that no call site is missing:

| Trigger family | Representative owners | Required live-value contract |
|---|---|---|
| Periodic instruction poll | Interpreter loop; a poll interval batches shutdown, budget, and GC checks. | Values live in the physical VM stack or a validated published JIT frame/root map at the poll point. |
| Generated-code loop/constructor helpers | Baseline safepoint and object/array constructors; Mid-tier string, typed-object, addition, and array helpers. | Publish roots before entering helper code; preserve/reload managed operands after collection. The code generator and frame scanner must agree on root-map state. |
| Mid-tier tagged addition | The graph builder snapshots the abstract operand stack before popping `lhs` and `rhs`; the x86-64 and AArch64 emitters publish that frame before calling `mid_tier_tagged_add`. The helper may collect when either operand is a string. | Source tracing confirms both operands are in the captured frame and included by `publish_frame_roots`. The C++ by-value copies are not independently writable roots. The current non-moving collector lets those copies remain usable after collection; any future moving collector requires reloading rewritten values from root slots. |
| Managed sequence append/flatten | Interpreter passes operands from live `PEEK` stack slots; baseline passes values from its active frame slots; Mid-tier snapshots the operand stack before removing the operation operands, and both native emitters publish that frame before calling the helper. | Source tracing closes these current caller paths. The helper receives `VjValue` copies and uses them after collection, so correctness depends on the current non-moving collector. A moving collector must reload rewritten values from writable root slots or use a rooted-handle ABI. |
| DB fallback materialization | Mid-tier DB-pair fallback publishes the callee, connection, SQL, and scalar parameters as roots; recovered virtual-pair values are constrained to `INT64`. | Preserve the caller roots until fallback completion; scalar parameters need no object roots. This does not close other DB result/materialization paths. |
| Mid-tier typed-object and JSON initialization | The emitters publish explicit field/key/value spills in addition to the operation frame. Mixed forms publish a scalar bitmap. Typed-object construction roots the new receiver on the VM stack before field writes; JSON construction roots its wrapper on the VM stack and converts marked integer fields immediately before storing them. | Object-field and JSON helper inputs are pointers into published root spills, not detached C++ copies. Their source values remain rooted across the pre-allocation collection. Verify all frame and spill ranges remain valid through stack growth; current callers reload VM slots afterward. |
| Mid-tier virtual DB-parameter recovery | The graph rewrite accepts the virtual pair only when both source nodes have `INT64` representation; deopt boxes `INT64` frame values before storing them in recovered VM slots. | The pair's two operands are non-pointer scalar values, so they do not require GC object roots. This specific recovery path closes under the existing representation check and boxing step; it is not evidence about root coverage for other virtual recipes or tagged references. |
| JSON key snapshot during deoptimization | The recovered VM stack extent is published before frame materialization. The helper creates the key array without an explicit collection safepoint, then the caller stores it into the recovered VM slot before processing the next frame value. | The source reference is held in the published frame/source-root table. The result becomes a VM-stack root before any later helper safepoint. A local snapshot cache duplicates the `VjValue` and relies on the current non-moving collector if reused later. |
| Typed-object recipe materialization | Recovered field values are pushed to the VM stack before collection; the object is allocated, pushed as another temporary root, and reloaded from that slot after a second collection before fields are written. | Stack capacity for all temporary fields plus the object is checked before pushing. After initialization, the object is copied to the recovered frame slot before the temporary stack range is removed. The local recipe cache is still a non-relocating `VjValue` copy. |
| Explicit diagnostics | Application-runner GC probe calls collection directly. | Diagnostic-only path; not a production safepoint or a performance result. |

The interpreter poll provides broad eventual collection coverage, while
helper-level calls collect before selected operations when operands need to
survive. This mixed scheme makes the root contract depend on generated frame
publication, stack-slot placement, and helper-specific sequencing. Before
changing it, close the per-call-site live-value map and decide whether the
long-term model is a uniform safepoint ABI with stack maps/root slots, or a
different explicit activation model. Do not assume that source-language
locals or arbitrary C++ temporaries are roots.

The virtual DB pair is a closed scalar case, not a missing-reference-root
case: the graph rewrite requires `VJ_MID_TIER_REP_INT64` for both operands,
and both machine-code backends box those values while materializing the
deoptimization frame. The broader safepoint inventory remains open for
managed references and C++ temporaries; do not generalize this scalar proof.

The Mid-tier tagged-add input contract is closed by source tracing for both
native backends: graph construction snapshots the abstract operand stack while
both operands are still present, then pops them to form the graph node;
codegen publishes that snapshot before entering the helper. The helper's
explicit collection occurs before the shared add implementation. The passed
`VjValue` copies are not rewritten by the collector, so their continued use
depends on the current non-moving heap and on the captured frame retaining
the same operand values. This closes only this helper's current input-root
path; it does not prove other helpers, transitions, or a future moving
collector correct.

Managed-sequence append and flatten have the same non-moving dependency but
three directly traceable caller forms. The interpreter passes `PEEK` values
while leaving those slots on the VM stack until the helper returns. Baseline
passes values from the active frame without reducing `stack_top` until after
the helper completes. Mid-Tier snapshots the abstract stack before resizing it,
and both native emitters publish the snapshot before calling the helper. The
append helper then collects before using its by-value collection and element;
flatten collects before reading its by-value collection. These current paths
have a source-visible root source, but the C++ copies are not relocated if the
collector ever moves objects. The long-term rooted-value design must either
pass writable root locations or reload post-collection operands from the
published roots; comments claiming caller retention are not a substitute for
that contract.

The typed-object and JSON initializer paths instead pass pointers into the
published JIT root spill for their managed input sequences. Their helper
collects before allocating the typed object or JSON wrapper, then uses the
published slots as its field/key/value source. The newly allocated receiver
or wrapper is pushed to the VM stack before subsequent managed stores. In the
mixed JSON form, scalar integer slots are converted only after wrapper
allocation and immediately before each store. The current collector is
non-moving, so these source-backed paths do not yet demonstrate relocation
support: a moving collector would need writable root slots and must ensure
the helper rereads their updated contents after collection. This distinction
separates pointer-backed root arrays from append/flatten's by-value copies;
it does not close every JIT spill or stack-growth transition.

The deoptimization materializer has a separate, explicit temporary-root
sequence. It publishes the recovered VM stack extent before restoring frame
values. For a virtual typed object, it checks capacity for all fields plus the
object, pushes each field to the VM stack, collects, allocates the object,
pushes that object, collects again, reloads it from the temporary VM slot,
writes fields from their temporary stack slots, copies the finished object to
the recovered frame slot, and only then restores the previous stack top. This
closes the current temporary-root ordering under the non-moving collector.

Virtual JSON-key recovery calls a helper that has no explicit GC trigger,
then stores its result in the recovered VM slot before processing the next
frame value, where another helper may collect. The source object is available
through the frame's published source-root mapping. The materializer also
keeps `VjValue` copies in local `virtual_snapshots`, `virtual_typed_objects`,
and `virtual_db_arrays` vectors to reuse values across frame slots. Those
vectors are native allocations and are not registered roots. Their current
reuse is safe only because the collector does not move objects and the
materialized value is also installed in a VM slot before the next safepoint.
A moving collector must replace these copied cache entries with slot/root
indices or an explicit relocatable root scope; otherwise a later cache hit
could restore a stale pointer even when the VM slot was updated.

## Migration design

### Phase 0 — establish the actual representation contract

- Inventory every value producer, decoder, direct bit-mask test, native ABI pack/unpack, FFI conversion, public ingress/egress, root registration, startup-image codec, and generated-code operation.
- Trace every managed reference from producer to last use across all allocation/GC safepoints: VM operand/local stacks, C++ temporaries, arrays/objects/upvalues, feedback/tier snapshots, task/Future/Promise state, native-runtime handles, and generated baseline/Mid-tier roots. For each edge, identify the owner and the exact root registration/restore/removal rule; record unresolved cases as a blocker to trusted dereference.
- Add focused representation tests for finite values, infinities, positive/negative quiet NaNs, signaling NaNs, NaN payload canonicalization, all tag families, boxed 64-bit integers, VM/native agreement, and serialization.
- Fix the NaN namespace at the canonical value constructor and every direct producer. Audit all tag predicates/decoders together. No math-specific workaround.
- Record object classification and native-handle scans in an uninstrumented ordinary-path profile plus separate diagnostic counts; do not infer a gain from the existing profile share.

Phase 0 must close the reference-liveness map before any unchecked internal object-header read is introduced. A page/object-start lookup is not an equivalent substitute: it establishes address membership at a moment, but not that a previously held value has not gone stale or crossed owner/lifetime domains. If the root audit finds values that can legally outlive their VM root scope, the value representation or ownership model must change before registry checks are removed from those paths.

### Phase 1 — close the host boundary

- Replace raw `VjValue` in the supported C++ embedding surface with scope-bound `LocalValue` and explicit `PersistentValue`. Define VM/scope identity, root-slot layout, epoch invalidation, persistent generation wrap, retain/release, thread transfer, shutdown invalidation, and typed errors.
- Replace `vj_vm_native_enter/leave` TLS swapping with a checked, owner-affine VM-entry scope. A failed entry must stop the operation; it cannot install a foreign VM in TLS and continue. Inventory every current entry call site across interpreter/JIT execution, startup, event-loop callbacks, promises, networking, and worker completion; classify its thread and route foreign completions through the owner queue. Put immutable owner identity in the VM context before the first standard-library allocation, remove the separately synchronized process-global `VjVM* -> thread` map, and make task/UV owner fields assertions of the same invariant rather than competing ownership authorities.
- Split the private runtime-native entry convention from the public explicit-context embedder callback. Inventory all ~40 native registration callers, the full supported C++ API, and lower-level C-linkage/FFI transport separately; migrate each boundary in one versioned contract change and reject invalid/stale handles deterministically.
- Propagate shutdown failure through the lifecycle API: wrong-thread shutdown returns an error without unregistering or freeing the VM; owner teardown keeps context identity alive until UV/resources, workers, promises, task roots, tiers, and heap are fully drained. The destroy result is successful only at the terminal `destroyed` state.
- Keep raw-pointer internals behind private runtime headers. Do not expose them as a second public compatibility route.

### Phase 2 — unify runtime and generated-code use

- Define one canonical tag classifier and layout consumed by interpreter, baseline, Mid-tier, native runtime, async activation records, and GC scanners.
- Give native-owned values a typed generation handle or move them into the same managed heap; decide using measured lookup/escape frequency and root ownership, not convenience.
- Move validity checks from per-operation predicates to checked boundary import and explicit debug assertions. Preserve GC root/liveness barriers independently.
- Bump bytecode/native ABI/startup-image identities together; old artifacts fail closed and rebuild.

### Phase 3 — prove usefulness, not merely correctness

- First compare primitive classification, mixed object access, boxed-int arithmetic, native-tier transitions, external API round trips, and async callbacks for correctness and per-path cost. These are diagnostic microbenchmarks only and cannot claim product performance.
- Then use ordinary `vj run vjblog/api.vj` and an equivalent Node workload, including full response bodies, database semantics, concurrency, ready/first-request timing, graceful shutdown, CPU, RSS, and counterbalanced repetitions. Keep the current SQLite sync/async execution-model difference explicit or add a matched asynchronous control.
- Accept a performance claim only if the ordinary default path improves beyond the observed spread without changing semantics; report artifact restore and source-cold startup separately.

## Integrated runtime-core architecture decision (2026-09-25)

The adjacent investigations are now treated as one runtime-core design, not
independent optimization patches. The selected architectural direction is:

1. **One VJ language-value contract across execution tiers.** Interpreter,
   baseline and Mid-tier code, runtime helpers, async activations, GC visitors,
   and startup-image restore use the same canonical VJ value semantics and
   internal ABI. There is no second native interpretation of VJ object tags.
   Values owned by another VM/runtime or by the host are explicit handles at
   the boundary; they are not smuggled through a generic object-pointer tag.
2. **One fixed owner thread and owner context per VM, not one process-global
   heap or a transferable ambient VM context.** The context owns its heap,
   roots, scheduler/event-loop identity, and artifact ABI. Separate VMs remain
   isolated. VM mutation, execution, allocation, GC, and promise settlement
   run on the fixed owner thread; workers return VM-free completion records to
   that owner. Trusted internal operations may rely on ownership established
   by that context; public/FFI ingress must validate owner, generation, kind,
   and scope before converting a handle to an internal value. This removes
   repeated global membership lookup by changing the provenance contract, not
   by weakening a predicate. Owner identity is installed before bootstrap
   allocation and retained until all owner-side teardown has completed.
3. **Keep objects non-moving during the value-boundary migration.** The
   present direct-pointer `VjValue`, generated code, FFI, and public mutable
   layouts do not yet have a complete relocation/pinning contract. Retain a
   correct full mark/sweep collector and the now-implemented size-class slot
   reuse. A minor/generational collector is a later option only after every
   managed store, root, and externally mutable object is covered by one
   barrier/rescan rule and a minor/major stress suite. The standalone `GenGC`
   is not part of the selected VM heap architecture.
4. **Keep process-global observation out of mandatory object lifecycle work.**
   The owner heap is the authority for live managed objects. Diagnostic
   enumeration and process totals are snapshots/aggregations, not reasons to
   link every object into a global chain or update global accounting on every
   allocation. Before changing these paths, establish all supported readers,
   no-active-VM behavior, worker/owner transfer, and shutdown synchronization.
5. **Keep startup serialization separate from runtime pointers.** The startup
   image contains an ABI-versioned, relocatable graph and immutable metadata;
   restore rebuilds owner-local values/roots. No process address, host handle,
   socket, thread, or live runtime registration is serialized. Warm-image
   readiness and source-cold compilation remain separate performance goals.

This is a contract-level architecture decision; it does not approve a concrete
tag bit layout, pointer cage, collector generation policy, or public C++ class
syntax. The value representation may remain NaN-boxed or change only after the
full encoder/decoder/generated-code/artifact audit. Native helper code must
either consume this same internal value ABI or marshal through an explicit
typed boundary; maintaining parallel VJ object classifiers is rejected.

### Dependency order and evidence gates

| Order | Design/implementation unit | Must be true before proceeding |
|---|---|---|
| 0 | Freeze matched product workloads and retain source-cold, valid-image, first-request, steady-state, CPU/RSS, and profiling records separately. | Ordinary `vj run` selector, complete response/semantic checks, build identity, graceful shutdown, counterbalanced Node controls, and database scheduling differences are recorded. |
| 1 | Close the runtime value/root/owner ledger, owner-thread lifecycle, and next-major embedding API contract. | Every producer/decoder, public raw-value ingress/egress, FFI/native transition, generated-code use, root lifetime, startup-image encoding, foreign-thread request, and shutdown failure has an owner and invalidation/error rule. VM ownership begins before bootstrap allocation; destruction remains owner-affine through complete async drain. Legacy green scheduler and duplicate collection APIs are either proven supported and redesigned or explicitly retired with consumer inventory. |
| 2 | Implement the single internal value/runtime-context contract and checked host handles as one versioned migration. | VM/native parity, stale/forged/foreign-handle rejection, root lifetime across allocating safepoints, shutdown/thread transfer, and artifact/ABI rejection all pass. No raw compatibility route remains. |
| 3 | Re-profile the ordinary workload and run counterbalanced product A/B for the trust-boundary/ownership migration. | The same build and selector show a causal change outside the established run spread; no microbenchmark or synthetic route is performance acceptance. |
| 4 | Choose collector evolution from complete store/root inventory and measured mark-versus-sweep CPU. | Every managed store has a barrier or documented rescan, including generated stores and embedding writes; repeated minor/major GC proves old-to-young survival and eventual reclamation. Until then the full collector remains authoritative. |
| 5 | Address remaining request costs by measured upper bound: feedback-site map, tier admission/graph cost, activation/DB handoff, and any source-cold compiler stage. | Each mechanism has a same-workload owner/worker attribution, a bounded expected ceiling, correctness evidence, and ordinary-path A/B before it is promoted. |

The current measurements make linked-image restore a competitive warm-start
path for this application; they do not make source-cold startup complete. The
roughly 2–3x long-run throughput gap cannot be assigned to any single visible
profile frame. A newer default-selector attribution capture shows feedback,
object-validation, tier-dispatch, lock, allocation, and copy costs spread
across many request functions. It does not prove that the value/ownership
migration is the dominant performance cause or that it is sufficient for
Node parity. The cross-tier value/ownership contract remains the first
correctness-driven architecture target because the raw-value and owner
boundary is a correctness and lifetime defect as well as a measured hot-path
cost. Its performance value must be established by an ordinary-path A/B after
the full producer/root ledger closes. GC generation work, feedback indexing,
and async activation remain dependent tracks, not bundled into one speculative
rewrite.

## Decision gates and non-goals

Do not implement the representation migration until the inventory identifies every public raw-bit ingress and generated-code consumer. Do not begin with a pointer cage, moving GC, HTTP-only shortcut, or cached validity result. Do not remove stale/forged rejection. Do not use a microbenchmark result as evidence of Node parity.

This design addresses a measured value-validation cost and a broader representation correctness risk. Even if it eliminates all registration-check samples, the measured contribution alone cannot close the full throughput deficit. Request allocation/GC, feedback/tiering, async/DB handoff, and source-cold compilation remain independent evidence tracks.

## Public-header boundary audit (2026-09-26)

The public-header audit confirms that the host boundary is broader than the
three VM global/call functions. The relevant declarations and their current
contract shape are:

| Surface | Current declaration shape | Boundary consequence |
|---|---|---|
| Value construction | `VjValue` is a public 64-bit word; inline `vj_value_obj(VjObj*)` encodes an arbitrary object pointer without a VM, generation, or lifetime token. | The representation itself cannot prove which VM owns a pointer or whether its allocation is still live. Every raw-word import requires contextual validation before trusted dereference. |
| VM global input | `vj_vm_define_global` and `vj_vm_set_global` accept `VjValue` plus a `VjVM*`; current implementations copy the word into VM global storage. | The API names the destination VM but does not encode or document a checked source owner/lifetime in the type. |
| VM global output | `vj_vm_get_global` copies the stored word to a caller-provided `VjValue*`. | The returned word has no scoped or persistent type. The API does not pair this result with the explicit returned-root release operation. |
| VM calls | `vj_vm_call` and `vj_vm_call_value` accept raw callee/argument words and return a raw result word. | Call ingress needs validation of callee and every argument against the destination VM; result ownership must be represented consistently with its release path. |
| VM stack | `vj_vm_push` accepts a raw word; `vj_vm_pop` and `vj_vm_peek` return raw words. | Push currently releases a value previously registered as a host-call return root after transferring it to the VM stack. Pop and peek do not encode a borrow scope or establish a caller-owned persistent root. |
| Public arrays | `vj_array_new`, `vj_array_push`, `vj_array_pop`, `vj_array_get`, and `vj_array_set` expose raw `VjArray*` and `VjValue` without a VM/context parameter. | The API cannot perform an explicit destination-VM ownership check. Allocation reads ambient `current_vm`; when that is null, the allocator links the object into the process-global `g_objects` chain. These declarations combine host-facing and runtime-internal use and need to be split or given an explicit owner/context contract. |
| Task bridge | `vj_vm_task_submit[_opts]` accepts raw callee/argument words, then copies and roots them in an owned task record before admission. | This is a distinct transfer boundary with documented borrow duration and task-owned roots; the redesign must preserve this useful explicit transfer rule while validating the imported values. |
| Native callbacks | `VjNativeFn` passes argument arrays and return values as raw `VjValue`. | The callback ABI needs an explicit owner-bound call scope and a defined rule for returning, retaining, or rejecting managed values. Private runtime callbacks must not share an ambiguous public embedder contract. |

The implementation confirms only the specific behavior stated above: global
input copies the word into VM storage; global output copies it back without
creating a host root; stack push transfers one matching tracked host-call
return root after a successful push; stack pop removes the stack root and
returns the word; and peek copies a stack word without a new root. Call
results add returned-root entries, while `vj_vm_release_returned_value` selects
the first matching raw-bit entry, so equal-valued results do not identify a
unique lease at the public API. Task submission copies and roots values in its
task record. A global read is protected only while the corresponding cell
continues to hold the value; it is not equivalent to a retained host handle.
Public object
allocation derives its owner from ambient `current_vm` and falls back to the
process-global object chain when no VM is current. This makes allocation
provenance depend on hidden entry state, rather than on the explicit VM
argument present in neighboring operations. This audit does not establish
that every returned raw word is unsafe in a current supported call sequence.
It establishes that the public API types do not express a uniform
lifetime/ownership contract and that the call and storage boundaries must be
audited before internal validation is removed.

`VJ_API` annotations also do not by themselves enumerate the supported
external surface: several declarations in these headers lack the annotation,
while the headers are included by runtime implementation code. The complete
inventory must combine header declarations with the build's symbol-visibility
and export rules and actual downstream consumers. A declaration lacking
`VJ_API` must not be called internal-only until those three sources agree.

This finding also exposes a contract mismatch with
`docs/design/vj-runtime-c-abi-embedding-foreign-host-contract-2026-08-31.md`.
That contract broadly groups `VjValue` and GC objects under VM/GC ownership
and tells hosts to use root/pin/release APIs, but it does not enumerate which
individual public operations create, transfer, borrow, or release those roots.
The current call-result root tracking and task-record roots do not, by
themselves, define the lifetime of values returned by every global, stack,
array, constructor, debugger, and callback API. Before the migration, the
embedding contract must be reconciled against each declaration and its
implementation; neither document may imply a guarantee that lacks an
operation-level rule and evidence.

### Collection API ownership and GC audit (2026-09-26)

The public collection APIs are two different ownership systems and cannot be
grouped under one generic “array-like value” rule:

| Type/API family | Construction and storage | Managed-value ingress/egress | Root and release evidence |
|---|---|---|---|
| `VjArray` (`vj_array_*`) | `vj_array_new()` allocates through `ALLOCATE_OBJ(..., VJ_OBJ_ARRAY)`, initializes element slots to null, and accounts its backing buffer to that VM object. | `push`/`set` copy raw `VjValue`; `get`/`pop` copy raw values out. These operations do not validate values or create host result roots. `get` can materialize typed DB rows before reading. | The array is VM-managed and its live elements are scanned by the GC. `pop` removes an element from that root; the returned raw value has no new root. The public API has no `VjVM*` parameter to state or check owner identity. |
| `VjList` (`vj_list_*`) | `vj_list_new()` separately allocates the struct and item buffer with `vj_heap_alloc`; `vj_list_free()` frees both. It sets `obj.type = VJ_OBJ_ARRAY` but has `items/count/capacity`, not `VjArray`'s `elements` layout. | `set`/`push`/`unshift`/`insert` store raw words; `get`/`pop`/`shift`/`remove` return raw words. No common checked codec or host-root lease is present. | The constructor shown does not register the list with a VM heap or global object registry, and the collection API requires explicit free. The GC array destructor/marker interprets `VJ_OBJ_ARRAY` as `VjArray`; therefore this standalone layout must never be admitted to that GC object path. |
| `VjMap` / `VjSet` (`vj_map_*`, `vj_set_*`) | Constructors separately allocate their structs and entry/order buffers with `vj_heap_alloc`/`vj_heap_calloc`; explicit free releases those buffers. Their headers use `VJ_OBJ_OBJECT`. | Map keys/values and set values are raw `VjValue` copies. Reads return raw words. Hashing/equality may classify or dereference reference values; the entry operations do not establish an owner-bound root. | The standalone constructors do not register the containers as VM GC objects. VJ stdlib typed-map/set slots separately call `vj_stdlib_collections_mark_roots()` to mark entries, but that roots contents only for those slot-owned containers; it does not confer VM ownership on arbitrary public `VjMap*`/`VjSet*`. |
| `VjIterator` / `vj_iterator_*` | Iterator state is created over a raw collection value. | `next` and `unpack` return raw `VjValue` with no host-root lease. | The VM iterator root visitor marks `iter->collection` while the iterator is owned by VM state. Public raw iterator results do not gain independent retention. |

This audit confirms a structural ownership split: GC-managed `VjArray` values
and manually freed embedding collections share `VjValue` payload words but
not an owner, root, or release contract. The standalone collection layouts
must be treated as non-GC host containers unless they are redesigned around
an explicit VM owner and traced lifetime. Reusing `VJ_OBJ_ARRAY` or
`VJ_OBJ_OBJECT` tags does not make them VM-managed objects. Before changing
internal value checks, the implementation inventory must enumerate every
conversion between these containers and managed arrays/maps/sets, every
callback that can allocate while a value is only in a standalone container,
and every destructor path. This is a source-level ownership finding; it does
not claim a reproduced crash or quantify its performance cost.

### Debugger, exception, and task-error boundary audit (2026-09-26)

| Surface | Current source behavior | Lifetime/root consequence |
|---|---|---|
| `vj_debugger_set_var` / `vj_debugger_set_object_field` | Accept raw `VjValue` and copy it into a local/upvalue/global/array/object field through debugger helpers. | These are raw ingress paths into VM roots or managed fields. The debugger object supplies a VM for variable lookup, but the setter signature does not carry an owner or retained-value token; the object-field helper has no VM parameter at all. |
| `vj_debugger_get_var` / `vj_debugger_list_fields` / `vj_debugger_eval` | Return `VjVarInfo::value` or a raw `VjValue`. `list_fields` allocates a separate result block and copies child values; the header asks the caller to free that block. `get_var` can copy from a frame slot or global cell; `eval` can also execute calls. | Debug pause/frame/global roots keep their source values alive only while those roots remain intact. The separately allocated result block is not registered as a VM GC root, and returned values have no explicit scope lease; resume, stack change, global update, or later GC can outlive the incidental root. |
| `vj_vm_throw_value` / `VjRuntimeException::value` | `throw_value` first creates/replaces the current exception and then copies the supplied raw word into `current_exception->value`; it does not perform an ingress decode. | GC explicitly marks each pending exception payload and cause chain, so the exception becomes a root after assignment. An arbitrary supplied pointer can therefore enter the root scanner without admission validation. |
| `vj_vm_get_exception` | Returns the current `VjRuntimeException*` directly. Its payload is traced while the exception remains current. | The exception and its payload are owned until clear/replacement/free; the public raw pointer does not encode that lifetime. A copied payload value has no independent retained root. |
| `vj_vm_task_error_value` | Copies `VjVMTaskError::value` to the caller. Creation tracks a managed payload in `future_result_roots`; error release removes that retained future root and frees the error. | This is a borrow from the task error/Future lifetime. The API returns only a raw word, so callers can keep it after the corresponding error release without an independent lease. |
| Direct public native `vj_vm_call_value` | The public native arm validates the callable and each argument against canonical value encoding, managed-object liveness, and target-VM ownership; it copies admitted arguments into stable storage, publishes the callable and arguments on the VM stack for callback duration, validates and temporarily roots the result, then restores stack depth. | The prior unrooted host-argument defect is closed for this call arm and covered by a callback-triggered-GC test plus foreign-argument/cross-VM rejection. Other public raw-value APIs and the scoped-handle ABI migration remain open. |

These paths share the same missing abstraction: a public or debugger operation
can turn a raw word into a GC-visible root, or expose a value whose incidental
root is about to disappear, without a typed admission/borrow operation. The
design must put validation and root acquisition before the first VM read,
callback, mutation, or allocation that can collect; egress must return a
scope-rooted local or explicit persistent handle. Debugger inspection needs a
scope spanning a full protocol response, while task errors need either a
Future-tied scoped borrow or an explicit retain operation. Exception payloads
must be decoded before installing them in the traced exception chain. Native
callback argument roots must be established before invoking user/native code.
These are source-proven contract gaps, not claims of a reproduced crash.

### Design consequence

The next-major embedding contract must separate three categories that the
current header surface conflates:

1. **VM-internal values** are private, owner-context-bound values. Their
   provenance follows from the VM execution invariant, and GC liveness follows
   from explicit roots/safepoints. Internal hot predicates must not perform a
   process-global registry lookup per operation.
2. **Scoped host values** are checked values valid only while an explicit
   owner-thread VM scope is active. Import checks VM identity, generation,
   kind, and scope before constructing an internal value. The scope provides
   temporary roots for values returned to host code and invalidates them when
   it ends.
3. **Persistent host values** are explicit retained handles. Their retain,
   release, cross-thread transfer, shutdown invalidation, and stale-generation
   behavior are defined independently of the VM operand stack. They cannot be
   plain copies of an untracked pointer-bearing `VjValue`.

Array and collection APIs must therefore receive an explicit context or use
opaque owner-bound handles; a raw `VjArray*` plus pointer-bearing words cannot
remain the canonical embedding contract. Runtime-private array operations
should use private owner-context functions rather than being made public by
the same header. Native callbacks also need two deliberate contracts: a
private runtime callback whose values are already internal to the active VM,
and a public embedder callback whose values are scoped/checked handles. A
single raw callback type cannot safely express both roles.

No implementation choice is made here about handle bit layout, whether
scoped handles are slot indices or opaque pointers, or the exact C++ wrapper
syntax. Those choices follow the complete supported-header/ABI inventory and
the root-lifetime ledger. Existing users of the headers must be inventoried
before declarations are moved or retired; a compatibility path that continues
to accept unchecked raw words would invalidate the new contract.

### Cross-language evidence and VJ adaptation

The design choice is supported by boundary mechanisms in mature runtimes, not
by copying their value encodings:

| Runtime mechanism | Problem addressed and cost | VJ adaptation |
|---|---|---|
| Node-API handle scopes and persistent references | A native callback gets values rooted for the callback scope; nested scopes bound temporary root growth; an explicit persistent reference extends lifetime. Scope bookkeeping and retained references consume memory, so callers must close scopes and release persistent references. | Give each host/native entry an owner-VM scope. Keep temporary values rooted in that scope; provide an explicit persistent handle for escape. Use a compact owner-local scope arena so the boundary cost does not become a process-global lookup in internal execution. |
| JNI local and global references | Local references are valid on the creating thread and are released at native return; global references are explicitly deleted. This allows a moving GC to find and update host-held references. Reference tables consume VM resources and local references must be bounded in long loops. | Make owner thread and call scope part of host-value validity. Use retained references only for values that actually escape the operation. VJ currently has a non-moving collector, so relocation is not the immediate requirement, but precise reachability, owner validation, and teardown invalidation still are. |
| Go cgo pointer rules | GC pointer provenance is determined by allocation origin, not static pointer type; retained C pointers require pinning and memory containing unpinned Go pointers cannot be passed as if it were plain C storage. The rules constrain interop, but avoid making arbitrary managed pointers invisible to the collector. | Do not let a 64-bit `VjValue` disguise an unchecked cross-owner pointer. Marshal across the boundary as a checked value handle and define whether the payload is borrowed, copied, or retained. Do not import Go's pinning model into VJ without a moving collector. |
| Rust FFI opaque types | Opaque types hide layout and use distinct types to prevent accidental cross-object calls at compile time. This helps Rust callers, but C callers and stale runtime values still require runtime lifetime and ownership rules. | Keep internal VJ objects opaque to embedders and use distinct public handle categories. Static wrapper typing complements, but never replaces, runtime VM/generation/scope validation. |

The primary sources are the [Node-API object lifetime documentation](https://nodejs.org/api/n-api.html#object-lifetime-management), the [JNI design specification](https://docs.oracle.com/en/java/javase/20/docs/specs/jni/design.html#referencing-java-objects), the [Go cgo pointer rules](https://go.dev/src/cmd/cgo/doc.go), and the [Rustonomicon FFI opaque-struct guidance](https://doc.rust-lang.org/nomicon/ffi.html#representing-opaque-structs). The common design principle is explicit provenance and bounded lifetime at interop edges, with ordinary internal execution kept free of host-handle bookkeeping. The cost is real: handles and root scopes require storage and lifecycle operations. VJ should pay that cost at explicit crossings and escape points, not on each internal tag check or object access.

### Required Phase 0 closure

The first syntax-level declaration inventory is now reproducible:
`scripts/analysis/inventory_value_boundary.py` parses the Clang C++20 AST
for headers that directly spell a raw value or managed pointer type. Release
staging currently copies all 622 headers below `include/vj/`. Of these,
78 headers directly spell `VjValue`, `VjArray`, `VjObject`, `VjString`,
`VjFunction`, or `VjClosure`; the AST found 780 declarations with those
types and no parse failures. Of the declarations, 247 are in physically
shipped `*_impl.hpp` headers. The current application-runtime archive
contains exact C-link symbols for 18 of the recorded functions, including
call, global, task, stack, exception, and returned-root operations from
`vm.hpp`. The machine-readable inventory, header-tree digest, and archive
digest are in
`docs/research/evidence/vj-value-boundary-2026-09-26/raw-value-header-declarations.json`.
The refreshed current-build manifest records header-tree SHA-256
`55995121f67be465c9f1bb37de74298979713c1779b523baee8642360fc7e282` and
ReleaseFast archive SHA-256
`56101c0867912e03b753682c99c568f5f230778fb66fccb48b52c8fc26a5e390`. The
refreshed scan retains 780 direct-value declarations and 18 exact C-link
matches; the in-tree prototype changes do not add another raw-value entry or
change that exact symbol set. An exact-symbol miss does not mean a
C++-mangled function is unavailable.
This manifest is a lower-bound syntax inventory, not the final supported
API or lifetime ledger.

Regenerate after a ReleaseFast build:

```bash
python3 scripts/analysis/inventory_value_boundary.py \
  --archive "$VJ_ARTIFACT_ROOT/lib/libvj_application_runtime.a" \
  --output docs/research/evidence/vj-value-boundary-2026-09-26/raw-value-header-declarations.json
```

Use `--check` with the same arguments in a later verification run. The
archive and header digests make stale evidence visible; this command does
not certify header support or value ownership.

The immediate migration consequence is concrete: a VM-internal trusted-value
type cannot become a real boundary while the release still ships raw value
constructors, VM storage entry points, and implementation headers together.
The next ledger pass must classify each exact symbol and each public wrapper
by external use, trusted runtime use, root ownership, return lifetime, and
replacement API. Current source callers of `vj_vm_get_global`,
`vj_vm_pop`, and task submission include both runtime modules and tests;
removing the declarations without migrating those callers would merely move
the same raw path behind another name. Header curation, owner-scoped host
handles, and private runtime entry points must land as one versioned boundary.

The 18 exact C-link symbols in the application-runtime archive have the
following source-level disposition. An exact link symbol is evidence of a
callable function in that archive, not evidence that external use is supported.
Rows marked mixed must be split by caller domain; they cannot be fixed by
changing the shared predicate alone.

| Symbol | Current value/root behavior | Migration disposition |
|---|---|---|
| `vj_vm_call` | Reads a global callee, then forwards raw arguments/result to `call_value`. | Public checked scope entry plus private trusted runtime call. |
| `vj_vm_call_value` | Classifies the raw callee and calls it; some result branches install a returned-value root. Raw tagged function/closure payloads can reach pointer use before contextual owner validation. | Validate callee and all arguments before effects, then invoke one trusted internal entry; return a scoped local. |
| `vj_vm_task_submit` | Forwards raw callee and arguments to `submit_opts`. | Public scoped submission or private trusted task admission according to caller. |
| `vj_vm_task_submit_opts` | Copies raw words into a task record and registers returned roots before queue admission; owner-thread check occurs, but per-value provenance is not established first. | Validate the full value set against the owner VM before copying/rooting; transfer roots atomically to the task. |
| `vj_task_set_close_on_cancel_files` | Copies raw file values into a task-owned array. | Private typed resource/cancellation API; prove task root and close ownership before publication. |
| `vj_vm_task_error_value` | Copies a stored raw reason to an output pointer. | Return a scope-rooted reason under the task/error owner's lifetime. |
| `vj_vm_make_await_reject_error` | Stores a raw reason in a task error and conditionally tracks its object root. | Private trusted rejection constructor; checked conversion for any host-originated reason. |
| `vj_vm_release_returned_value` | Removes a matching raw-bit value from the VM returned-root table. | Replace public use with scope close or generation-checked persistent release; keep private root transfer distinct. |
| `vj_vm_define_global` | Allocates a name and stores the raw value in a VM global cell. | Check owner/kind/liveness before any allocation or mutation; use a private trusted cell store internally. |
| `vj_vm_get_global` | Copies a cell's raw value out without a new returned-root lease. | Return a scoped local while the cell remains a VM root. |
| `vj_vm_set_global` | Stores a raw value; if absent, delegates to `define_global`. | Check value before either update or definition, then store a trusted value. |
| `vj_vm_push` | Pushes a raw value, then releases a matching returned-value root if present. | Make root transfer explicit from a scoped/persistent input to the VM stack. |
| `vj_vm_pop` | Removes the stack root and returns the raw value. | Install a scope root before removing the stack root. |
| `vj_vm_peek` | Returns a raw copy while the stack retains the root. | Return a borrowed scoped local whose validity ends with the scope. |
| `vj_vm_throw_value` | Stores a raw payload on the current exception after initiating a throw. | Validate/retain a host payload or use a private trusted throw; define exception-root release. |
| `vj_exception_value` | Constructs an exception array using the ambient allocator and returns a raw value. | Private VM-owned constructor or explicit owner-scoped public exception creation. |
| `vj_exception_value_with_payload` | Embeds a raw payload in a new exception array. | Require an owner-proven payload and a rooted construction scope. |
| `vj_vm_record_request_dispatch` | Reads a raw closure pointer for tier feedback; it is not a host value operation. | Keep private to the compiler/runtime request-dispatch ABI. |

This table closes the current behavior and proposed domain for those 18
symbols only. It does not close aliases, C++-mangled functions, wrapper
methods, collection operations, generated-code references, or downstream
consumers. The remaining Phase 0 ledger must prove each such edge before the
first hot-path registry check is removed.

### Exported versus supported API classification

The refreshed archive/header evidence distinguishes three facts that were
previously easy to conflate:

| Evidence | Current result | What it proves |
|---|---|---|
| Exact C-link symbol in the ReleaseFast application-runtime static archive | 18 of the 780 direct-value declarations match exactly. | Those 18 names can be linked from this archive; this alone does not declare them supported embedding API. |
| Explicit `VJ_API` annotation among those 18 declarations | 2: `vj_vm_call` and `vj_vm_record_request_dispatch`. | These declarations are intentionally marked for shared-library visibility by the macro; the latter is a runtime/generated dispatch hook, not a value API for embedders. |
| Release header staging | All 622 `include/vj` headers are copied, including implementation headers. | Internal declarations are currently shipped as source headers, so header location alone does not establish support status. |
| Downstream consumer inventory | No third-party consumer corpus is present in this repository. | External use cannot be classified as absent; compatibility impact must not be inferred from repository-only `rg` results. |

The current `VJ_API` count is not an exhaustive dynamic-library export map:
the measured artifact is a static archive, and exact symbols can be linkable
without being part of the supported ABI. Conversely, a C++-mangled symbol or
generated-call target may be usable by an in-tree consumer despite lacking
`VJ_API`. The old public boundary is therefore **partially classified**:
in-tree caller domains are known for many functions, while external support
and third-party use remain unknown.

The ABI redesign proceeds from the new contract rather than perpetuating this
ambiguous surface. The new installed header set will contain only the checked
embedding API (`VjValueScope`, `VjLocalValue`, `VjPersistentValue`, typed
scalar values, and supported VM lifecycle operations). Runtime, compiler,
generated-code, and test-only declarations move to non-installed private
headers with private linkage where code generation requires a symbol. For
every legacy function, migration records both its in-tree caller target and
whether it is removed from the supported API; there is no unchecked wrapper
kept solely because its old declaration happened to ship. The ABI version
change and release note must enumerate the removed/replaced entry points.

The caller split is already required by current product code. Direct
`vj_vm_call_value` calls occur in the runtime application runner and
startup preparation, as well as VM dispatch, event-loop, reflection,
network, Promise, debugger, and standard-library code. Direct
`vj_vm_get_global` calls occur in baseline and Mid-tier compilers,
application/startup paths, VM standard-library modules, and the public
`VmGuard` wrapper. These are current source-file references confirmed by
the code graph and text search; they include declarations and wrappers, so
they are not a count of dynamic calls. A single public-to-internal rename
would leave either the host boundary unchecked or trusted runtime calls
paying handle conversion. The migration must introduce distinct typed
entry signatures and move each caller to the correct domain.

### In-tree call-site migration routing (2026-09-26)

The exact-symbol source scan was repeated against the current tree. The
following are caller families, not dynamic-call counts; definitions,
declarations, wrappers, and generated adapters are distinguished from
ordinary call sites in the source review.

| Legacy entry family | Confirmed in-tree consumers | Destination under the resolved design |
|---|---|---|
| `vj_vm_call` | `src/main.cpp`, `src/tools/test_runner.cpp`, `src/runtime/application_runner.cpp`, `src/runtime/startup_prepare.cpp`, `src/runtime/l5.cpp`, and `src/workflow/runtime/workflow_vm.cpp`. | These are all in-tree CLI, test, runtime, or workflow consumers; migrate them to a private typed call entry. Separately expose a checked scope-based call function only as the supported embedding API. The in-tree call sites do not prove external API use. |
| `vj_vm_call_value` | `src/runtime/application_runner.cpp`, `src/runtime/startup_prepare.cpp`, `src/stdlib/array_lib.cpp`, and VM event-loop, debugger, dispatch, network, Promise, reflection, and application modules. | In-tree runtime callers still need migration to one private typed invocation entry, while actual embedding callers need a checked scope/handle API. The public native arm now validates and roots its inputs during callback execution; that fix does not complete the public/private split or make every caller's raw values trusted. |
| `vj_vm_define_global` / `get_global` / `set_global` | Interpreter and compiler tiers; application/startup state; VM standard-library modules; debugger; `VmGuard` and C++20 forwarding wrappers. | Interpreter/compiler/runtime callers use private global-cell operations over `VmValue`. `VmGuard` and the separately supported embedding API use checked scoped handles. Reads returned to a host acquire a scope root before leaving the global-cell protection domain. |
| `vj_vm_push` / `pop` / `peek` | Interpreter and VM call/unwind machinery, public interop wrappers, and `VmGuard`. | VM execution uses private operand-stack operations over `VmValue`. Keep an embedding stack API only if it has an explicit scope/handle contract; otherwise remove this raw stack surface from installed headers. |
| `vj_vm_task_submit[_opts]`, cancellation-file transfer, task-error read, await-reject creation | `src/vm/vm.cpp`, `src/vm/vm_task_interop.cpp`, `src/vm/vm_stdlib_task.cpp`, and `src/vm/vm_stdlib_promise.cpp`. | Promise/task runtime code uses private task admission with already-trusted values and atomic task-owned root transfer. Any supported embedding task API imports a complete checked value set before queue admission and returns a Future-tied scoped error or persistent handle. File cancellation uses a typed owned resource, not a generic managed value. |
| `vj_vm_release_returned_value` | `src/runtime/l5.cpp` and VM task/call transfer internals. | Public callers use persistent-handle release or scope close. Internal call/task transfers use a root-slot identity, never a raw value-bit search. |
| `vj_vm_throw_value`, exception constructors, task error payload | Interpreter unwinding; VM filesystem, DB, network, Promise, and task modules; baseline result handling. | Runtime code uses private `throwValue(VmValue)` and exception construction over the active owner scope. External throws import a checked local before exception allocation or installation. Task error roots remain owned by the Future and are promoted explicitly if they escape. |
| `vj_vm_record_request_dispatch` | `src/vm/vm_stdlib_dispatch.cpp` plus its VM/runtime implementation; related native generated dispatch uses a distinct integer-bits callback hook. | Keep as a private tier-feedback/generated-code ABI with a typed callable identity. It is not an embedding value API and must not be bundled into the public handle redesign. |

This mapping converts the migration from a rename exercise into a caller
split: compiler/interpreter/stdlib paths must stop calling C-link adapters,
while real host operations cross the boundary exactly once. The repository
also contains tests and runtime orchestration that call the public-named
functions; those are migration consumers, not proof that those symbols must
remain public. Third-party compatibility remains unknown, while the approved
ABI-major-change direction avoids preserving an unchecked path by default.

### Hot registry caller map: runtime and request paths (partial)

The current ReleaseFast request profile sampled
`registered_object_contains()` and `vj_gc_is_registered_object_impl()`.
CodeGraph caller tracing plus direct source inspection establishes this
concrete runtime path:

| Call path | Value domain at this point | Proven fact | Remaining Phase 0 proof |
|---|---|---|---|
| `native_net_server_reply_json_impl()` / `native_response_frame_reply_json_common()` → `vj_vm_json_stringify_value_owned_impl()` → `stringify_value_owned()` | Runtime native callback operating on current request VM arguments | Both response terminals pass `args[4]` or `args[1]` to the VM JSON serializer. The interpreter's `call_native()` points `args` into the VM value stack; the baseline native adapter points it into the baseline frame and publishes the operand top before the callback. | Continue tracing each child value's root through deferred field materialization and allocation safepoints; the direct public native callback ingress is now covered separately by the regression below. |
| Native callback entry by execution tier | Interpreter, baseline, Mid-tier, or public host call | `interpreter.cpp::call_native()` derives arguments from the live VM value stack and leaves the operands there through callback return. `baseline_compiler.cpp::baseline_call_synchronous_native()` publishes the active frame's operand top to the VM stack before invoking the callback. Mid-tier generated `call_closure()` publishes frame roots before passing the positional argument window to `mid_tier_call_closure_values()`; `publish_frame_roots()` emits the current frame's locals and stack, preserves argument positions, and publishes `jit_roots`, `jit_root_count`, and authoritative mode. The GC marks published spill roots and omits corresponding physical slots only for a structurally valid, disjoint authoritative window; overlapping or invalid windows retain conservative physical scanning. Public `vj_vm_call_value()` now validates the callee and arguments before effects, copies admitted arguments to stable storage, roots the callee/arguments for callback duration, validates and roots the result, and restores stack depth on exit. | Treat interpreter, baseline, and Mid-tier argument windows as internal values only after frame provenance is established; retain GC's disjoint-window validation and conservative fallback. The direct host-native lifetime/owner defect has a forced-GC and cross-VM regression. The full public/private invocation split, scoped-handle ABI migration, and alternate callback/error/reentry cases remain open. |
| Ordinary async HTTP route invocation | Mixed: `route.async_handler_bits` comes from the source application's Router; Request and Response are constructed by the VM from its active request frame. | The native worker entry receives `app` and `handler` as arguments to the VM native callback. Interpreter dispatch leaves those argument slots on the traced VM stack until the callback returns; baseline dispatch publishes the operand top before entering the native function. `native_net_server_run_native_workers_impl()` runs the integrated owner loop synchronously inside that callback. Its route-plan builder loads async handlers from `app.router.asyncHandlers`, and the owner loop remains active until shutdown, so the selected handler stays reachable through the rooted app graph during route-plan use. The VM entry builds a VM-owned Request, briefly roots it while constructing the VM-owned Response, then passes the handler and both VM-produced arguments through public `vj_vm_call_value()`. The call core roots the full call window before tier entry. If the call suspends, `vm_task_park_active_call()` copies the task activation above its park base before the call-window scope releases those roots. For each managed value, `vm_host_call_value_belongs_to_owner()` separately calls the registry-membership query and owner lookup; each query acquires `g_gc_registry_mutex`. With managed handler, Request, and Response, the source therefore requires six registry-lock acquisitions before dispatch. This is a structural operation count, not a CPU attribution or per-request benchmark result. The call is on the ordinary linked-image request path, not a prepared benchmark lane. | Keep route-plan admission bound to the VM and app generation; preserve the rooted app graph while the listener is active and the full call window through normal return or continuation park. Represent the handler and locally created arguments as owner-bound internal values and call through the future typed runtime entry. Preserve callback-reentry and suspension semantics. Measure this path's CPU share before ranking it against routing, JSON, and response work. Do not bypass the public wrapper at this one call site while other internal callers still depend on it. |
| `stringify_value_owned()` → `vm_json_stream_aggregate_value()` → `vm_json_stream_value()` | Recursive traversal of arrays and objects reachable from the response argument | The generic-tag classification path tests `vj_is_json()`, `vj_is_int()`, and `vj_is_object()`; those checks can perform registry membership queries. The recursive walker reaches the same classifier for child values. | Trace each child value's root from the caller's operand stack through deferred field materialization and any VM allocation; prove no host/native mutation can invalidate the borrowed object during traversal. |
| `builtin_object_set()` / baseline call feedback → `vj_runtime_feedback_observe_object_shape()` or `vj_runtime_feedback_record_call()` → `classify_value()` / `vj_is_object()` → registered-object lookup | VM-internal feedback observing values from the active baseline frame or call operands | Current stack samples show the object-shape observer and call-feedback writer entering checked predicates. The implementation uses the same public `VjValue` representation for these internal observations. | Prove exact operand/frame rooting across every feedback call and allocation; classify which feedback predicates are semantic validation versus internal type observation before replacing them with `VmValue` operations. |
| `vm_mark_roots()` → `vm_mark_value()` → `vj_is_obj()` → registered-object lookup | Collector scanning VM stacks, frames, globals, and other root sources | The collector invokes the shared predicate while traversing its root set; the profile sampled this path at GC safepoints. | Enumerate every root source and prove it contains only live canonical values before allowing owner-local tag classification; malformed host ingress must be rejected before it can enter a root. |
| `ffi_marshal_to_c_impl()` → `vj_is_obj()` | Foreign-function boundary | This is an independent caller of the shared generic-object predicate. | Preserve full type, owner, and liveness validation; enumerate C and callback producers before treating any value as trusted. |

The current ordinary linked-image VJBlog profile sampled 10,199 stack rows
during an eight-second capture overlapping 300,000 validated requests. A
registered-object lookup appeared in 1,357 rows (13.31% of sampled stack rows,
not exclusive CPU time). Caller classification found 540 rows under other
runtime-feedback operations, 204 under object-shape feedback, 117 under JSON
object lookup, 70 under VM object mutation, 15 under GC collection/safepoints,
and 411 whose trusted/internal call site remains unclassified. The top leaf
symbols also included `registered_object_contains` (218 rows),
`vj_runtime_feedback_record_call` (207), and `get_or_create_operation` (181).
These caller categories are mutually exclusive according to the summary
classifier's first-match rule; they are not mutually exclusive CPU costs.
The raw Instruments bundle was removed after symbol-only aggregation. The
profile and the full response-validated workload report are retained at
`docs/research/evidence/vj-value-boundary-2026-09-26/profile-diagnostics/`.

This attribution changes the first root-walk order: runtime feedback and
object-shape observation must be audited alongside JSON serialization before
any trusted-value accessor is designed. The JSON path is a confirmed caller,
not the sole or dominant cause. The profile is a mixed three-route diagnostic,
not a per-route measurement and not a performance comparison. The remaining
411 rows and every unprofiled caller prevent treating the current table as a
complete object-predicate inventory. Public FFI validation remains mandatory;
the profile does not justify weakening the shared predicate or adding a JSON-
specific bypass.

The public native-call gap was independently confirmed by source ordering, not
inferred from the profile: `vj_vm_call_value()` passed the caller's raw `args`
pointer directly to a native callback without validating or rooting the values.
The direct host-native arm now validates the callee and every argument against
the managed-object registry and target VM, copies arguments into stable
storage, publishes callee and arguments on the VM stack for the callback's
entire duration, validates and temporarily roots the result, and restores the
stack depth on every exit. The callee is checked before reading its object
header, so stale or foreign tagged pointers are rejected before dereference.
The same ownership execution scope is now used by
`vj_vm_register_native_ex()`, fixing native callables that were previously
allocated without the registering VM's owner context.

Regression evidence is in
`tests/vm/test_vm.cpp::vm_host_native_call_roots_arguments_and_rejects_foreign_values`:
the callback forces collection while holding a managed string argument, and
the test rejects both a foreign managed argument and a foreign-VM callable
before callback entry. The complete VM suite passed 438/438 and the focused
test passed 1/1. This closes the direct native host-call lifetime defect; it
does not complete the public/private invocation split, the full API owner/root
ledger, or authorize replacing shared value predicates on runtime hot paths.
The post-change ordinary linked-image HTTP reproduction still measures VJ at
about 45% of Node throughput and 2.93x Node CPU per validated response, so this
correctness fix is not a performance improvement. See the current
`docs/plan/vj-mainstream-performance-scoreboard-2026-09-26.md` and retained
paired JSON evidence for executable identities and full reproduction details.

Before beginning the representation migration, close the following evidence
items against the current headers and implementations:

- Enumerate every installed/public declaration that accepts, returns, stores,
  or calls through `VjValue`, `VjArray*`, `VjObject*`, `VjString*`, or a
  function/closure pointer. Classify it as public embedding ABI, runtime-private
  API accidentally exposed by a public header, or generated-code ABI.
- For every accepted public operation, specify which VM owns each managed
  input, whether the operation borrows, transfers, or retains it, how returned
  managed values remain rooted, and which operation releases or invalidates
  that root.
- Trace native callback values in both directions, including callback error
  propagation, VM reentry, allocation-triggered collection, and attempts to
  retain arguments after callback return.
- Find every existing caller that depends on raw `get_global`, `pop`, `peek`,
  array access, or callback results. Record migration targets before changing
  declarations; do not infer that an API is unused from its lack of `VJ_API`
  annotation alone.
- Confirm that VM ownership is established before all managed allocations,
  including public constructors called outside an active VM entry scope. If
  such constructors are supported without an owner context, their allocation
  domain and destruction rule must be designed explicitly. The current null
  owner path uses the process-global object chain and therefore needs an
  explicit shutdown/reclamation contract or removal from the supported API.
- Derive the supported external ABI from export maps/compiler visibility and
  real consumers together with the declarations. Do not use an annotation
  search as a substitute for ABI evidence.

These items are design gates, not a performance claim. The current profile
proves that the shared registered-object predicate is reached from several
ordinary request-path mechanisms, especially runtime feedback, but does not
prove that this boundary explains the full Node.js throughput gap.
Implementation begins only after the value/root/owner ledger and the public
API migration contract agree on every ingress and egress.

### Call-feedback operand lifetime audit (2026-09-27)

The hot runtime-feedback edge is now source-traced across the interpreter and
baseline caller families. In the interpreter, `OP_CALL` and its related call
paths derive the argument span from `vm->stack.value_stack.top` and invoke
`record_runtime_call_feedback()` synchronously before `call_value()` consumes
the operands. The checked-call and native-call paths likewise derive the span
from the still-live operand stack before entering feedback. In the baseline
tier, `baseline_call_cached_closure()` and linked-call helpers pass a span into
the active `VjBaselineFrame::slots`; that frame remains active until the
feedback call returns. The native-forwarding wrapper uses the same frame-owned
argument window.

`vj_runtime_feedback_record_call()` classifies the retained prefix of those
arguments and records a target observation. Site creation may grow C++
`std::vector` and `std::unordered_map` storage, but this code does not invoke a
VJ allocation or collection safepoint. Thus the argument pointers remain
rooted by their existing VM operand stack or active baseline frame during this
synchronous call; no extra root copy is required solely to survive the
feedback insertion itself. `vj_runtime_feedback_observe_call_target()` also
receives the still-live call operand and produces a profile record containing
identities and scalar metadata; the operation profile is owned by the runtime
function, and its mutable state is guarded by the VM owner-thread contract.

This closes the argument-span lifetime question for these feedback call
families only. It does not prove the values' provenance: `VjValue` is still the
same raw representation, and public global setters, stack operations, and
other host boundaries have not all been shown to reject forged, stale, or
foreign-owner payloads before storing them. It also does not close object-shape
feedback, Mid-tier spill roots, generated-code safepoints, clone/snapshot
publication, or collector root-source inventories. Therefore feedback
classification still cannot switch to an unchecked object-header read. The
next Phase 0 step is to finish ingress provenance and the remaining feedback
caller/root map, then design the distinct trusted internal value before
changing hot predicates. No performance claim follows from this source audit.

### Object-shape feedback and field-access root audit (2026-09-27)

The object-shape feedback caller set is now traced through the interpreter,
the baseline tier, and the HTTP-frame capability provider. The profile-relevant
operations are `vj_runtime_feedback_observe_object_shape()`,
`vj_runtime_feedback_record_object_load()`, and
`vj_runtime_feedback_record_object_store()` in `src/vm/runtime_feedback.cpp`.
The observation path first uses the generic checked object predicate, then
reads the object's shape metadata. HTTP frame tokens use their authenticated
frame lookup, and native dynamic objects use the installed
`native_runtime_dynamic_object_shape_impl` provider. Feedback insertion uses
the runtime-profile C++ containers and scalar observations; these functions do
not call the VJ collector or allocate a managed VJ value.

Interpreter object loads call feedback after pushing the loaded value back to
the VM operand stack. Interpreter object stores call it after the field update;
the feedback record itself has no VJ collection safepoint. Baseline loads keep
the receiver in the active baseline slot while it is copied to
`feedback_receiver`; after a successful load, the result replaces the operand
slot before feedback reads the receiver copy. Baseline stores read receiver
and value from active frame slots and update the frame only after recording.
These facts close the immediate operand-liveness question for the feedback
functions themselves, alongside the call-feedback audit above.

The interpreter field-load boundary exposed a real root-lifetime defect. Both
interpreter dispatch implementations popped the receiver into a native local
before calling `vj_vm_get_object_field_impl()`. That helper can materialize a
lazy field through a callback, and the current HTTP request loader can
allocate managed values. The callback contract does not prohibit VM reentry or
collection. A new ordinary interpreter reproduction returned a lazy receiver
as a temporary, forced collection inside its field loader, and observed that
the receiver was no longer registered when the callback resumed. The test
failed before the fix.

Both interpreter field-load implementations now retain the receiver in its
existing traced operand-stack slot through HTTP-frame lookup, object
validation, and lazy-field materialization. On success they replace that slot
with the loaded result, preserving the bytecode stack effect without an extra
root allocation; on failure they remove the receiver after producing the
canonical error. The baseline and Mid-tier paths continue to rely on their
published frame roots. The forced-collection reproduction now passes, as does
the full VM suite at 439/439. This closes this interpreter receiver-lifetime
edge only; it does not close the complete callback/API surface or authorize
unchecked object-header reads. The same-workload product benchmark and its
limited performance interpretation are recorded in the current evidence
bundle. The registered-object predicate remains an evidenced hot-path cost,
not a proven explanation of the full Node.js gap.

### Nested VM-scope owner admission (2026-09-27)

The owner-entry audit found that `VmExecutionScope` checked immutable VM
ownership only when the thread-local current VM differed from the requested
VM. The retained private `vj_vm_native_enter_impl()` primitive can set that
TLS pointer from any thread, so a subsequent nested scope treated thread-local
identity as proof of thread ownership and skipped the owner check. TLS records
which VM a call intends to use; it does not authorize access to that VM.

`VmExecutionScope` now validates immutable owner identity on every non-null
admission, including nested scopes. The regression deliberately installs the
VM in TLS from a worker thread before constructing a scope; the scope rejects
admission. This closes the bypass through scope-based entry points. The raw
TLS primitive and product call sites that still use it remain in the Phase 0
entry inventory and must be removed or replaced with explicit owner-checked
entry scopes; this fix does not certify all VM entry paths.

The first C++20 runtime suite run exposed 1,391 failures in existing VM-call
fixtures. Reverting the scope change produced the same failures, establishing
that they were already present: those fixtures allocated native functions,
closures, and other managed objects without entering their owning VM, then
passed ownerless values to checked host ingress. The fixtures now create those
objects inside an owner-thread allocation scope. With that precondition
corrected, `zig build test-cpp20-runtime` passes 10,751/10,751, including the
TLS-preinstalled foreign-thread regression. No performance gain is claimed;
this is an owner-correctness gate required before internal value
classification can rely on VM ownership.


### Native HTTP owner-scope migration (2026-09-27)

The follow-up migrated the three ordinary native HTTP integration entries—the
request callback, pre-poll VM task pump, and post-batch owner checkpoint—from
raw TLS enter/leave calls to `VmExecutionScope`. Failed owner admission now
fails the request or stops that listener scheduling pass instead of running VM
work from an invalid thread. A second boundary audit found that a foreign
thread could preinstall the VM into TLS before attempting a nested scope;
scope admission now checks immutable owner identity on every non-null entry.
The runtime test fixtures that created managed functions and closures outside
their owning VM scope were corrected to follow the ownership contract. The
current `zig build test-cpp20-runtime` run passes 10,757/10,757. The focused
HTTP async-route regression passes forced GC, continuation headers, VM/native
settlement, and rejection checks; debug and ReleaseFast builds pass.

This closes the product-source raw TLS call sites outside the private helper
definition and its explicit regression fixtures. The private helper remains
available internally and still needs a final retirement decision after all
test-only consumers are moved. A five-pair ordinary `vj run` comparison
measured 31.0% of Node's throughput, 2.62x CPU per validated response, and
3.22x request p95, with all responses validated and all VJ runs selecting a
linked image. These figures are a current score refresh; they do not attribute
the remaining gap to this ownership boundary or claim a performance effect.
See the
[`owner-scope admission refresh`](../research/evidence/vjblog-current-performance-2026-09-27/README.md#owner-scope-admission-refresh-2026-09-27)
for executable identities and the complete raw results.
