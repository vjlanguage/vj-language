# VJ Native Call Boundary Redesign

## Status

Proposed design for the greenfield execution architecture. This document records a root-cause decision; it is not a performance result.

## Root cause

The current native path still treats a synchronous direct call as a scheduler operation. `run_native_direct_call` enters a child `ComponentJobFrames` record, transfers arguments through the checked frame layout, repeatedly calls `advance`, and then retires the child through `finish_call`. This preserves correctness, but it creates a scheduler-shaped cost for a call that has no suspension, host effect, or collection requirement.

The cost is structural: frame creation, ownership bookkeeping, cursor publication, boundary polling, and result transfer are paid even when the callee is a small pure function. Changing the host implementation language cannot remove that cost because the boundary contract itself requires it.

## Mature-language principles applied

- **Rust MIR:** make inlining a compiler decision over an effect-checked intermediate representation. A call is removed only when the callee body is available and its semantics fit the caller; otherwise the call remains explicit.
- **Go ABIInternal:** use one internal representation for ordinary calls and pass fixed-shape values in registers or caller-owned slots. Keep adapters only at real external ABI boundaries.
- **V8:** separate optimized synchronous code from deoptimization and runtime exits. A runtime exit is explicit and rare; it is not the representation of every call.
- **Swift ownership:** preserve ownership and borrow facts in the lowered representation. Eliminate copies only when the compiler proves that the value cannot be mutated or observed after the borrow.
- **LuaJIT/JVM:** execute a region of compatible operations as one compiled unit and leave the region only for a typed guard, allocation slow path, exception, or effect.

These principles imply that a scheduler frame is a boundary representation, not the universal representation of a function call.

## New call classes

The replacement compiler assigns every call site one of three classes:

1. **Inline region**
   - Callee is available, synchronous, effect-free, non-escaping, and within the inlining budget.
   - Callee CFG is merged into the caller checked CFG before native lowering.
   - No child frame, managed-call request, or call-site polling remains.

2. **Native frame call**
   - Callee is synchronous and typed but too large or recursive to inline.
   - Caller and callee use one internal native ABI with caller-owned activation storage, typed value locations, and one return continuation.
   - The call is a normal native call. It does not enter `ComponentJobFrames` and does not create a scheduler boundary.
   - A callee may request a typed slow path. The slow path returns to the nearest safepoint, not to a synthetic child scheduler frame.

3. **Scheduler boundary**
   - Call can suspend, await, perform a host or external effect, throw across an effect boundary, invoke an indirect target, or require collection that cannot be completed in the current borrowed region.
   - The checked frame and scheduler own this boundary explicitly.

The compiler must reject a class assignment that cannot be proved from the checked program. It must never infer a fast class from a benchmark flag or runtime environment variable.

## Internal ABI and ownership contract

The native ABI carries a function's checked shape descriptor, scalar arguments in fixed locations, aggregate arguments by immutable borrow or caller-owned result slot, and a safepoint token. A callee may mutate only its declared result locations and owned temporaries. The ABI records the registers and slots that remain live across a call, following Go's internal ABI principle, so the runtime does not conservatively spill the entire component frame.

Each native region has:

- an effect summary: pure, allocating, host, async, indirect, or throwing;
- an allocation summary: zero, fixed bounded demand, or dynamic demand;
- a root map for safepoints;
- an ownership summary for borrowed and moved values;
- a deoptimization or slow-path target when the proof no longer holds.

A fixed bounded allocation is served from the region's allocation cursor. If capacity is insufficient, the region publishes its root map and returns a collection request to the scheduler. The scheduler may collect and resume the same native continuation. This keeps allocation failure as a real runtime boundary without making ordinary allocation a child-frame call.

## Five execution strategies

The five existing strategies become coordinated lowering products of this common contract, rather than five independent schedulers or ABI families:

- baseline native lowering;
- optimized native lowering;
- JIT/trace lowering;
- checked interpreter fallback;
- diagnostic/reference lowering.

They share the same checked CFG, value shapes, effect summaries, root maps, internal ABI, and scheduler boundary protocol. Packaging selects the available products; execution selects a compatible product by proof and policy. No strategy may reintroduce a separate direct-call frame model.

## Migration order

1. Add an effect/allocation/ownership summary to checked call sites and validate it against the existing CFG.
2. Build a compiler-side inline-region pass for small acyclic synchronous callees. Emit source maps and proof diagnostics.
3. Add the internal native ABI and caller-owned activation slots for non-inlined synchronous calls.
4. Replace `run_native_direct_call` with region execution and typed slow-path returns. Keep the existing scheduler only for class 3 boundaries during migration.
5. Remove the child-frame direct-call path after representative source and artifact lanes pass correctness and lifecycle tests.
6. Re-run the fixed VJBlog and Express-equivalent workloads. Attribute startup and request CPU by call class before making any Node comparison.

## Acceptance gates

- Every ordinary source and artifact invocation passes the existing HTTP semantic contract.
- Tests prove suspension, host effects, indirect calls, exceptions, borrow violations, and allocation slow paths still reach the scheduler correctly.
- A diagnostic profile reports counts and CPU time for inline regions, native frame calls, and scheduler boundaries.
- No performance claim is made until the product path uses the replacement call classes and the same workload is re-measured.
