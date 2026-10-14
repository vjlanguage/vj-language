# VJ Native Continuation IR

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document defines the compiler contract required before VJ can lower a
multi-`await` async body to the native stackless task path. It is intentionally
separate from the current LLVM emitter implementation. The current emitter
can lower a verified single-await slice, but it must not treat the source CFG
as a resumable CFG for a body with several suspension points.

The design is informed by the current V8 organization:

- `JSAsyncFunctionObject` owns the logical async activation.
- `AsyncFunctionAwait` records resume mode and continuation state.
- Promise reaction jobs enter a compiler-owned resume dispatch.
- Each resume point has an explicit frame-state contract rather than relying
  on the machine stack that existed before suspension.

References:

- <https://github.com/v8/v8/blob/main/src/builtins/builtins-async-function-gen.cc>
- <https://github.com/v8/v8/blob/main/src/builtins/promise-reaction-job.tq>
- <https://chromium.googlesource.com/v8/v8/+/master/src/interpreter/bytecode-generator.cc>

## Current VJ boundary

VJ already has the required runtime ownership primitives:

- `VjNativeContinuationFrame` owns the logical suspension state.
- `stackless_resume_state` selects a resume entry.
- Heap continuation slots retain managed values through the native ownership
  registry.
- Promise completion enqueues the owning task and does not require the
  original native stack to remain alive.

The missing compiler contract is a precise mapping from each suspension point
to the values and control state needed by its continuation. A source IR value
that was produced before an `await` cannot be reused on a resume path merely
because its LLVM SSA value is still present in the generated function.

The plan now supplies a lowering-owned slot contract for the stackless path.
Each live scalar value receives a stable logical slot, is stored through the
native continuation ownership API before suspension, and is reloaded at the
corresponding resume entry. A strict linear multi-block body with one await per
block is now admitted and emitted through the same explicit state builder.
Branched or merged multi-await bodies, exception-crossing states, and
unsupported managed aggregate representations still require explicit CFG
splitting, frame ownership, and exception-state lowering before admission.
This keeps the V8-style materializable activation boundary explicit without
pretending that a source-block scan is a complete continuation compiler.

## Required IR model

Before native lowering, an async function with more than one suspension point
must produce a `NativeContinuationPlan` with the following information for
each state:

```text
state id
suspension instruction
resume block
resume mode (resolve or reject)
live values at suspension
slot index and representation for every live value
exception/defer scope identity
source CFG successor and terminator contract
```

The plan is compiler-owned and immutable after validation. It is not a runtime
heuristic and it is not inferred again by the Promise implementation.

### State construction

For every await boundary:

1. Split the owning IR block immediately before and after the await.
2. Create a suspend edge that stores the state id and returns the pending
   sentinel.
3. Create a resolve resume edge that loads the awaited result and enters the
   post-await block.
4. Create a reject resume edge that enters the language exception path with
   the original error value.
5. Preserve the original successor and PHI predecessor relationship after the
   post-await block.

The transformation must be performed once at IR level. LLVM must only lower
the resulting ordinary blocks and explicit continuation edges; it must not
discover await blocks by scanning function names or replaying source blocks.

### Live-value spill contract

A value is live across state `N` when it is defined before the suspension and
used by any reachable instruction after the suspension. Such a value must be
assigned one stable continuation slot unless it is proven to be reconstructible
from immutable parameters or constants.

Each slot carries:

- the IR type and representation kind;
- the packed native bits format;
- whether the value is a managed root;
- the state range in which the slot is live;
- the reload type required by the continuation block.

Slot stores occur on the suspend edge, not opportunistically while translating
unrelated instructions. Slot reloads occur in the resume block before the
first use. This makes GC, cancellation, and deoptimization boundaries
explicit and auditable.

`IR_ALLOCA` locals may reuse an existing heap slot only when their ownership
and lifetime analysis proves that the slot has the same representation. A
native pointer to a temporary LLVM alloca is never a continuation slot.

## CFG and exception requirements

The first implementation may admit only reducible, acyclic async CFGs, but it
must support branches and merges. It must reject, before code generation:

- a loop or irreducible edge;
- an await block with more than one await;
- a resume path whose PHI inputs are not fully reconstructed;
- a defer or exception scope that crosses a state without a serialized scope
  record;
- an unsupported aggregate representation or missing ownership operation.

Rejection must select the managed fiber path and emit a reason for compiler
diagnostics. It must not partially emit native blocks and then fall back.

The exception path is part of the state plan. A rejected await must enter the
same language-level catch/finally routing as the VM, and it must clear the
pending subscription exactly once. A native resume must never re-enter the
public `awaitValue` wrapper as if that wrapper owned the user activation.

The current native runtime now publishes an explicit reaction mode on the
continuation frame when the future callback wakes the owner. The dispatcher
routes fulfilled reactions to the typed value entry and rejected reactions
to a future-consuming error entry that raises the original language value.
This mirrors V8's separation between Promise reaction jobs and async-function
resume control; it does not yet serialize catch/finally scope identity across
an arbitrary native state.

## LLVM lowering contract

The LLVM backend receives a validated plan and performs only these operations:

1. Emit one dispatch block that selects state zero or a validated resume
   entry.
2. Emit one resume entry per plan state.
3. Emit typed slot stores and reloads using the plan's representation metadata.
4. Lower ordinary IR blocks exactly once.
5. Redirect only the explicit suspend, resolve, and reject edges generated by
   the plan.
6. Verify that every generated LLVM block has one terminator and that every
   PHI incoming block is an actual generated predecessor.

The emitter must not translate an original await-owning block twice, use an
LLVM SSA definition from the initial path on a resume path, or infer the next
state from block layout order.

## Tiering and OSR relationship

The continuation plan is an activation contract, not an optimization tier.
Baseline/native execution may use it immediately when the body is proven
safe. Feedback-driven tier-up can later specialize the post-await regions,
but every optimized continuation must retain a deoptimization target that
restores the plan's slots and state id.

OSR is valid only at a plan-defined safe point. Entering optimized code from a
loop or a post-await block without reconstructing the plan is invalid. This is
the same distinction as V8's optimized code deoptimizing to a materializable
interpreter frame rather than guessing machine-register meaning.

## Verification gates

The implementation is not accepted until all of the following pass:

1. A two-await linear fixture with a managed value live across both states.
2. A branched two-await fixture with a merge after the second state.
3. Resolve and reject tests for every state.
4. Forced GC between suspension and resume.
5. Cancellation before completion and a late completion callback.
6. Native/VM result and error parity.
7. Native trace proving one logical task, one state transition per await, and
   no fiber allocation for the admitted path.
8. A real VJBlog database handler using the same plan.
9. The repeated populated Node/VJ matrix at concurrency `1/4/16/64`.

No throughput or GA credit is assigned from a compiler-success-only result.

## Implementation order

1. Add the immutable plan data structures and liveness analysis.
2. Add IR block splitting and PHI/predecessor repair.
3. Add typed spill/reload lowering for scalar values and extend the ownership
   contract to managed values only when their packed representation is proven.
4. Add resolve/reject state dispatch and verifier checks.
5. Port the two-await and branched fixtures.
6. Enable the real database handler only after the fixtures and GC/cancel
   gates pass.
7. Re-run startup, I/O, VM/native parity, and the Node matrix.
