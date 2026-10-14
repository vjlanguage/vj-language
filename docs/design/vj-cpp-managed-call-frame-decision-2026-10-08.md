# Unified managed call and frame contract

Status: selected implementation direction. No implementation switch or performance gain is established by this document.

## Evidence and limits

The ordinary C++ source product has passed 121 semantic/source/artifact commands. Two alternating real CPU-profile pairs validate 360,000 read responses. JIT load, binding, catalogue and retirement records resolve 166–191 weighted milliseconds of generated-function leaves; only 0–2 weighted milliseconds of VJ leaves remain unresolved under the disclosed nominal clock mapping.

Six disjoint driver, invocation, activation, host bridge and result-conversion leaf groups account for 403–454 weighted milliseconds. Generated body computation alone is smaller than these boundary groups. SQL phase comparisons separately show similar query CPU across VJ and Node. These findings justify changing a recurring execution boundary rather than introducing another preparation policy.

The samples are statistical weights, not exact CPU counters or removable costs. Serialization, allocation, primitives, I/O and worker handoff remain independent owners. This design cannot yet explain all historical CPU excess or promise a speedup. See the retained CPU/code ownership acquisition under `docs/plan/evidence/cpp-real-cpu-code-ownership-20261008T013838Z/`.

## Mature mechanisms and tradeoffs

- [V8 Sparkplug](https://v8.dev/blog/sparkplug) uses interpreter-compatible frames and shared runtime conventions. Borrow consistent frame/root layout and ordinary compiled calls; retain explicit cursor mapping and cold-compilation budgets. Do not copy JavaScript's dynamic type policy.
- [Go's internal ABI](https://go.googlesource.com/go/+/refs/heads/master/src/cmd/compile/abi-internal.md) makes argument/result placement, closure context and stack obligations explicit. Borrow a compiler/runtime calling contract. VJ must independently authenticate its managed handles; Go's register assignments and growable goroutine stacks are not selected.
- [LuaJIT's frame definitions](https://raw.githubusercontent.com/LuaJIT/LuaJIT/v2.1/src/lj_frame.h) distinguish language, C and continuation frames with a traversable chain. Borrow explicit frame kinds and continuation ownership. Do not adopt compressed frame tags or architecture-specific layout before the VJ contract is qualified.
- [Swift's AsyncContext](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/ABI/Task.h) carries parent and resume linkage with explicit allocation/lifetime rules. Borrow persistent async context separation. Native synchronous frames must never survive suspension; Swift ARC and executor behavior are not assumed to match VJ.

## Alternatives

| Alternative | Addresses | Remaining structural cost | Decision |
| --- | --- | --- | --- |
| Move repeated signature checks earlier | Static admission repetition | Call/Return still traverses the outer executor; frames and host conversions remain | Necessary invariant, insufficient redesign alone |
| Unified typed frames, synchronous entry table and builtin contract | Repeated call/return action dispatch and value translation | Business work, allocations and native scheduling remain | Selected direction |
| Eager whole-program optimization | Inlining and cross-function lowering | Source startup and compilation cost may grow | Evaluate later against cold-source gates |

## Ownership and data model

The immutable admitted program owns function identities, concrete signatures, slot layouts, roots, capture descriptors, checked call sites and stable executable entry slots. Scalar representation alone does not prove nominal/concrete type compatibility. The implementation must preserve the checked type identities already owned by the source/artifact admission boundary rather than inventing trusted metadata in the runtime.

Each ProgramExecution owns stable frame storage and a last-in-first-out frame chain. Shared execution-global pooling may supply backing blocks, but independent tasks cannot share one rewind cursor. Frame views contain function identity, storage bounds, initialization bits, checked cursor, caller linkage, return destination and root descriptor. No active view moves when another frame is entered.

Current ActivationStorage already uses one contiguous PMR allocation. Initial storage initialization remains unchanged; selective zeroing is not part of this decision. Captured mutable locals remain authenticated cells, never borrowed pointers into retired frame storage.

## Call, return and tier behavior

Static synchronous calls use the admitted call site and entry table. Generated code invokes the target under the common frame contract and transfers raw typed results into the caller destination; it does not emit a Call/Return action to the outer interpreter for every language call.

Cold interpreted bodies enter through the same contract as a normal execution tier. Publication is serialized on the execution owner after background compilation. Code owners and descriptors outlive all active borrows. This is not a new product flag, an HTTP shortcut or a prepared benchmark lane.

Dynamic closures still authenticate program, environment, generation, concrete signature and lifetime. Async calls create scheduler-owned tasks. Await preserves owned continuation state after every native synchronous callee has retired. The entry point's entire transitive static graph remains checked before effects; code generation may stay demand-driven.

Internal builtins consume checked frame/argument views and return through the typed destination. Foreign/public embedding boundaries retain their required authentication and representation conversion. Do not keep a permanent wrapper that routes every internal primitive through the replaced tagged argument-vector owner.

## Roots, reentry and failure

Before collecting or effectful operations, the caller publishes its checked position and initialized live slots. Callee arguments are initialized before the callee frame joins the active chain. Allocation before publication sees caller argument roots. Return transfer initializes the receiver before retiring the callee, with no intervening collection.

The collector sees one coherent chain across interpreted, compiled, async and reentrant host execution. Each borrowed argument/result buffer belongs to the active frame, so nested calls cannot overwrite a caller's shared scratch storage. No C++ exception may unwind through unqualified generated code.

Failure and cancellation unwind entered synchronous frames exactly once, preserve the first cause and leave accepted native work registered until acknowledgement. Cancellation polls belong at entry, backedges and effect boundaries; they cannot depend on returning a Call action. Existing depth and explicit storage budgets remain enforceable before stack exhaustion. Scope cancellation and resource retirement remain separate production gates.

## Implementation order and retirement

1. Extract the common frame view, stable owner and root traversal from the current activation owner. Integrate interpreted execution first; do not introduce a parallel frame store.
2. Publish authenticated call-site/signature/entry metadata at its owning admission boundary, including public decoded artifacts and interactive catalogue extension.
3. Emit managed synchronous direct and closure calls with the same frame and root rules. Use the ordinary compiler owner for tier transitions.
4. Replace internal builtin argument/result translation at the typed boundary while retaining genuine foreign authentication.
5. Qualify the ordinary product and all affected C++ strategies, then remove the replaced scalar-only call selector and recurring action/translation owners. Retain historical tests as behavioral evidence, not production fallback.

## Required acceptance

Component gates: scalars, strings, records, variants, arrays, closures, concrete generic instances, recursive/mutually recursive calls, mixed tiers, forced collection, reentry, return-root transfer, depth/storage failure, cancellation, malformed metadata and failure unwinding. Cross-task interleaving must not reclaim another task's frame or native owner.

Product gates: complete static checking before effects, ordinary source and checked artifacts, current D14K reads, complete writes/errors/concurrency, scoped cancellation/resource release, clean installation and all affected C++ policies. Rust remains unchanged and cannot serve as a fallback.

Repeat the fixed uninstrumented matrix against Node and the exact preceding C++ binary. Report cold-source and valid-artifact startup, first valid response, throughput, p95, CPU/response and RSS separately. Improvement must exceed observed variation, and every existing threshold must remain satisfied. A failing gate prevents retirement/adoption; it does not justify a permanent alternate selector.

## Product disposition

This is a compiler/runtime ownership redesign for backend services and automation, not a language feature expansion. A single typed frame/call contract improves inspection, verification and repair. Complexity is concentrated in roots, persistent continuations, publication, reentry and unwinding. Adoption requires measured whole-product benefit, not component throughput or code volume.

## Review closure: cursor, turn handoff and publication

The ownership architecture reviewer found no blocker to the direction, with required constraints on independent execution cursors, root positions, reentry and publication. This is a design review, not implementation acceptance.

A checked cursor identifies the next instruction or terminator plus predecessor and block-entry state. At a call/effect boundary it names the operation about to execute. Phi inputs are committed as one transition before entering a post-phi safepoint. A caller waiting for its callee keeps the call position and an uninitialized receiver; successful return transfers the result and advances the caller cursor before its next collecting operation. The initial implementation reuses the current checked root-map semantics; no independent approximate liveness policy is introduced.

Physical native stack frames never survive Await or a scheduler turn handoff. Logical guest frames may remain in stable execution-owned storage when an internal poll requests a turn handoff. Such a handoff is distinct from language-level asynchronous suspension: spill the resumable cursor/state, propagate a yielded status through native borrows, then let the owner resume the deepest logical frame. A synchronous guest function must not be treated as completed or asynchronously awaited merely because the runtime yields its execution turn. Every caller pending a result remains rooted until its child completes or fails. This requirement avoids a native-call redesign that makes loop cancellation ineffective because the single owner never regains control.

The current executor does not provide a general instruction-budget yield; this handoff mechanism is required for the selected cancellation/safepoint contract, not claimed as an existing feature. Poll policy and cost need qualification before emission changes are adopted. No cancellation mutation may destroy borrowed native frames; unwind physical borrows before retiring logical state.

Entry slots and metadata references remain stable across accepted catalogue prefixes. Interactive append, artifact admission and lazy body publication authenticate their exact source/layout revision. Publication may replace an implementation entry under the same admitted function contract; it must not change borrowed descriptors or reclaim active code. Shared pool backing does not permit cross-execution rewind or shared nested-call scratch buffers.


## Return ownership implementation checkpoint

The common executor now transfers nested and final results before frame retirement. Initializer handoff stages preparation and replacement storage before atomically replacing the current frame and committing its cursor. This removes a failure path that previously advanced the cursor or emptied the frame chain before successful publication. A no-allocation replacement test and the typed executor suite passed under ASan/UBSan; ownership review found no remaining issue in this change. Evidence: `docs/plan/evidence/cpp-return-root-transfer-v2-20261008T021714Z/`. Generated calls still return InvokeDirect/InvokeIndirect actions to the outer driver; direct managed-call emission is not implemented by this checkpoint.


## First generated managed-call implementation contract

Generated direct and indirect calls will enter the common runtime call owner while their caller frame remains borrowed. The common executor may run the child only until its result reaches that caller; it must not execute the caller recursively. This intermediate implementation removes the caller Invoke action round trip but retains the common child driver. It is not the final direct entry-table ABI, and no speed improvement is assumed.

Native borrowing has independent depth (eight entries), cumulative generated-frame (128 KiB), and individual generated-frame (64 KiB) budgets. Generated stack layout calculation is shared with emission. Actual remaining thread stack is checked with a 64 KiB unwind reserve and 16 KiB runtime allowance before each borrow. Unsupported or unavailable stack bounds decline native entry; the normal interpreted tier remains available except where AOT requires a compiled entry. Denied nested entry propagates an internal Handoff through native callers before the top owner resumes the deepest logical frame. Handoff is distinct from language suspension and cannot reissue the pending call. OS stack bounds and architecture coverage require verification; budget values alone are not production acceptance evidence.

A child is prepared before publication. Caller pending-result state and cursor commit after child publication; its receiver remains uninitialized until return transfer. A mutable native cursor records the post-call position on Handoff. Failure propagates without destroying storage still borrowed by native code. Compiler completion publication is deferred while a native borrow is active.

Scratch is leased by logical depth from an execution-owned pool whose buffer objects have stable addresses. Different active frames receive distinct objects. Reuse is permitted only after the former frame retires, and buffers are not retained across a reentry on the same frame. This preserves reusable allocation capacity without sharing one active argument/root buffer across nested calls.


## Scalar call-selector retirement

The prior managed-call hook and copied eligibility selector have been removed from the common executor and its C ABI. All checked language calls now create common logical frames instead of entering the independent scalar strategy executor. Catalogue registration authenticates count and state-layout identity directly; it no longer installs an executable callback. This prevents the scalar native recursion path from bypassing the common native-borrow budget. Standalone scalar provider facilities and their tests are separate owners, not a managed-call fallback. Their independent acceptance is not asserted here.

Integration tests extend the checked nested-call chain to depths 8, 9, 64, 65, 129 and 512, alternate direct/indirect calls, consume each child result, assert a single leaf host effect and reject same-execution reentry. The AOT policy makes generated execution and budget handoff mandatory for this chain. A nested managed-string fixture forces collection in the child and after return, checking retained and unreachable heap values. Existing scheduler/closure tests cover async and closure interactions. Tests and product gates are still required to establish these claims.

Thread stack bounds use [Apple pthread APIs](https://github.com/apple-oss-distributions/libpthread/blob/main/include/pthread/pthread.h), [Linux pthread_getattr_np](https://man7.org/linux/man-pages/man3/pthread_getattr_np.3.html), and, for a qualifying Windows SDK target, [GetCurrentThreadStackLimits](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits). Current host qualification is macOS ARM64 only; unavailable bounds decline native entry and are not guessed.


## Catalogue content identity

Count and state-layout pointer checks are insufficient to reject a different function catalogue sharing the same layout. The common program now owns an ordered SHA-256 identity for each declared ABI function table. Serialization hashes explicit little-endian fields and counted tables, never native padding or addresses. Strategy catalogue records compute the same identity from their copied input. Registration and append require exact ordered identity equality and state-layout identity; the new regression rejects a same-size, same-layout owner whose function constant differs.

Lazy body materialization preserves its declaration identity. Tail identities are staged and storage is reserved before allocation-free publication. This authenticates the ABI tables visible to the auxiliary catalogue owner; canonical type and capture authority remains with the checked program admission contract. No new trust is inferred from a scalar signature or from hashing alone. Fingerprinting introduces admission work and must be included in cold-source measurement.


## Completed-call and compiler-publication safepoints

Managed callbacks commit the result/receiver and post-call cursor before any Handoff. If baseline work becomes ready while a native caller remains active, the callback or nested checked driver requests Handoff, unwinds all native borrows, and lets the top owner publish. This avoids holding completed child code indefinitely in a long compiled caller. It is still an internal owner handoff; general scheduler fairness and scoped cancellation polling are not established by this mechanism. Fifteen current component gates passed with unchanged source pins under `docs/plan/evidence/cpp-managed-callback-components-v3-20261008T030502Z/`. The ordinary product, performance matrix and installed scope require their own generation-specific results.
