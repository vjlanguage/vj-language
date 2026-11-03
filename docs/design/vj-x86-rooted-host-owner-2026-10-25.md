# Rooted x86 host admission through one effect owner

## Baseline and root cause

The frozen d00c39a7 producer passed three matched service rounds and the complete
product suite. The source Blog profile retains about24,000 checked operations;
CALL_HOST and CALL_DIRECT dominate. `publicDetailRoutes::text` extracts managed
SqlValue payloads and `authLoginRoutes::objectText` extracts JsonValue payloads.
The x86 emitter applies a scalar/string leaf predicate to all CALL_HOST entries,
rejecting their managed variant/optional results before calling the existing
rooted owner. An empty native host handoff-identity histogram cannot distinguish
these emitter refusals from actual host-owner declines. No per-intrinsic dynamic
count or causal CPU share is inferred from the aggregate opcode profile.

## Mature implementation comparison and design choice

[V8 Sparkplug](https://v8.dev/blog/sparkplug) uses interpreter-compatible frames
and shared builtin/runtime ownership. The pinned
[V8 baseline compiler12.4.254](https://github.com/v8/v8/blob/12.4.254/src/baseline/baseline-compiler.cc)
implements VisitCallRuntime through its common runtime-call interface rather
than another effect implementation. The existing VJ ARM emitter similarly sends
CALL_HOST through the dedicated callback. Source comparison informs the design;
ARM runtime evidence and artifacts do not qualify x86.

Broadening individual scalar cases keeps the incorrect rooted/leaf ownership
assumption. Copying host behavior into machine code would duplicate effect and
release contracts. Route every authenticated rooted CALL_HOST through the same
existing host callback. Non-Boundary plans already delegate to checked kernels,
including bounded allocating strings and managed payloads. Boundary plans already
probe the authenticated inline host owner; Unsupported retains the ordinary
scheduler Effect protocol. Strict borrowed-callee proofs remain unchanged.
Trace-region host admission remains restricted to its existing proven subset.

## Invariants defined before implementation

* Only exact immutable operation/frame/instruction identities are emitted; live
  pointers and serialized Operation relocations retain the same program owner.
* Generated code owns no value or host semantics. Managed outputs publish through
  existing checked slots; roots, shape/init proofs and helper exception handling
  remain with existing owners. No collection runs while native views are held.
* Success advances once and consumes one unit. Handoff preserves cursor/result
  and refunds the attempted unit. Failure/exception is terminal through the same
  propagation owner and cannot be retried as a successful effect.
* Missing host callback reports HostHelperMissing. Allocating checked-kernel
  declines report Capacity. Boundary-owner Unsupported reports HostDeferred,
  appended as reason10, never a permanent Operation-cache entry: capacity,
  cancellation and supported capabilities may change between attempts.
* Unsupported must publish no result/effect. Completed commits the owning host
  effect once. Async/unsupported operations retain scheduler Effect completion;
  pending Effect cancellation and failure settlement keep current lifetimes.
* Trace proof and strict borrowed-callee admission do not widen. The trace
  scalar/string predicate remains at the emitter's trace-region boundary.
* No second runtime, selector, adapter, value/GC model or eligibility cache is
  introduced. The machine-frame layout and old diagnostic reason values stay
  stable. Only the scheduler thread touches active frames and effect owners.

## Migration and acceptance

Replace rooted leaf filtering with exact-plan host admission and append
HostDeferred. Retain trace filtering. Verify raw Clock Boundary and managed
string kernel callbacks in runtime/image code, all statuses, missing helper,
zero budget and precise cursor/quantum. Verify transient Unsupported then checked
completion, a later native activation without permanent poisoning, explicit
pending Effect completion, cancellation and terminal host failure with observable
commit counts. Existing variant payload/ToLower and retained-reference GC tests
must pass. Keep inline checked reentry protection through a real trace-constrained
record/array scalar kernel while baseline host/variant operations become native.

After full product success freeze all sources and producer, then acquire three
unchanged coordinated GC-stressed source/program/AOT service rounds. Check
responses, effects, lifecycle and all tier receipts. Compare checked-operation
counts against all three d00c39a7 rounds; retain variation and uncertainty. Do not
infer typed/native proportions from mixed units or perform Node comparison before
complete current correctness. Evidence remains within256 MiB using authenticated
immutable deduplication. All seven optimization workstreams remain active until
their actual independent acceptance requirements pass.
