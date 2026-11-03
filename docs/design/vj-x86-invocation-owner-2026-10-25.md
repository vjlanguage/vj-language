# Rooted x86 invocation and capture boundaries

## Baseline and root cause

The d31a7512 producer passed its complete product suite and three matched service
rounds. Source Blog retains about11,000 checked attempts, dominated by about7,300
CALL_DIRECT operations. The emitter rejects managed return shapes before invoking
the existing direct-call owner. CALL_INDIRECT and MAKE_CLOSURE have existing
rooted callbacks but no x86 emission. These are related rooted-versus-leaf
capability omissions and must be repaired together. CPU cost remains unmeasured.

## Mature implementation and design comparison

The pinned [V8 baseline compiler12.4.254](https://github.com/v8/v8/blob/12.4.254/src/baseline/baseline-compiler.cc)
uses BuildCall and VisitCreateClosure to delegate to common call/construction
interfaces. Sparkplug retains interpreter-compatible activation state. The
existing VJ ARM emitter similarly routes all three operations to existing typed
callbacks. Source design is transferable; ARM artifact or test qualification is
not used for Linux x86.

Do not extend the strict borrowed-callee proof to admit arbitrary managed frames.
The rooted caller already has the durable state required to let its existing
owner choose borrowed execution, a managed child, async activation or checked
fallback. Generalize private indexed-callback emission so direct/indirect calls
and closure publication share the same SysV save/restore/status protocol. Native
code must not read or copy a managed return payload itself.

## Invariants before implementation

* Operation/frame/instruction/result bounds come from one immutable checked plan.
  Direct target is the checked target; indirect target resolution and captures
  stay with existing owners. Image code embeds indexes, not new source pointers.
* Synchronous Success advances once. Activation and CallActivation return
  Continue immediately with the exact cursor installed by the callback; no
  caller suffix may execute while a managed child owns the deepest frame.
* The callback owns callee budget consumption. Reload remaining before status
  handling; refund only the caller reservation on uncommitted Handoff. Rejection
  and exceptions are terminal through existing propagation. Zero budget yields
  without probing. Missing callback remains an explicit helper miss.
* DirectCall reason2, appended IndirectCall reason11 and ClosureDeferred reason12
  distinguish retryable declines from permanent Operation site caching. No
  dynamic target/environment/capacity miss becomes a permanent eligibility fact.
* Managed values stay in checked slots. Existing argument/result transfer,
  environment capture and root owners remain authoritative. No collection or
  retained frame view is introduced during a native borrow.
* Strict borrowed-callee, lazy site admission, generation validation, async
  ownership, cancellation and shutdown remain unchanged. Trace calls and closure
  publication remain outside trace regions. Module mutation/resume effects keep
  their current owner until separately justified.
* Shared closure completion already supports the native borrow without a second
  job guard. Its cursor advance is reconciled with the emitted exact next index,
  not an extra increment. All code/image versions retain the same frame ABI.

## Acceptance and migration

Reproduce the managed direct, indirect and closure callback gaps with raw runtime
and image fixtures. Test all statuses, missing callbacks, zero budget, exact
cursor, callee-consumed budget, and no suffix on activation. Then use one real
string-returning direct call, value capture and closure indirect call across
checked/native/image lanes and small/large quanta. Observe callbacks and consume
actual returned strings. Joint heap/task/environment GC must run only at scheduler
quiescence; cancel a partial caller/callee and verify peer isolation and capture
reclamation. Existing async, host, PHI, invalidation and frame tests must pass.

After full product success freeze source and producer. Acquire three unchanged
coordinated GC-stressed source/program/AOT service rounds, check tier/lifecycle
receipts, compare checked-attempt and handoff counters with the three d31a7512
rounds, and authenticate/deduplicate immutable data within256 MiB. No new Node
comparison before complete current correctness. Typed/native proportions, CPU,
timing, memory and performance confidence intervals remain unknown until their
actual compatible measurement and qualification requirements pass.

## Indirect selection boundary ownership

Independent review found a latent owner defect exposed by x86 indirect entry:
`run_native_indirect_call` installs a temporary pending selection boundary but
does not clear it when an inline host completes or declines. A suffix Yield
rejects the next advance; a following closure rejects the stale boundary.
An immediate Return can hide the defect by overwriting pending state.

The selection boundary is scoped to selection and admission. Clear it on every
non-activation return and exception. Transfer it only after a managed child has
been installed successfully; fused async entry owns its own cursor cleanup.
The guard must reference the stable caller execution, not the deepest child.
No host operation may be replayed after a committed Success. Unsupported remains
uncommitted and may retry through the checked owner. Add runtime/image tests for
inline completion and Unsupported followed by checked completion, with one-step
and large quanta and an intervening closure before Return. Explicit effect,
cancellation and terminal failure must remain on their existing owners.

## Host binding for minimal checked programs

The string/capture integration fixture admits successfully but runtime creation
fails before execution. The host binder unconditionally installs integer
division/remainder helpers and rejects a checked graph without Int, even when
neither helper is referenced. Other primitive host bindings are conditional on
their admitted types. Keep the same conditional rule for integer fallback
bindings: install them only when the graph has Int. An explicit integer host
signature remains fully validated; checked admission cannot admit an integer
operand/result without its type. Do not add an unused Int to the string-only
fixture to conceal this owner precondition. Existing integer and complete product
tests remain required, together with the unchanged minimal string/capture case.
