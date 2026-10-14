# VJ Async Activation and Tier Entry Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Decision

An async activation must have one owner across initial execution, suspension,
resumption, exception delivery, and terminal settlement. Tier selection is a
property of that activation. It must not create a second suspension owner or
invoke a synchronous entry ABI that cannot return an explicit suspended state.

The current async HTTP path does not meet this contract for baseline entry.
`vj_vm_invoke_native_tier_impl` rejects continuation-capable functions before
baseline admission, and `baseline_tier_invoke` also rejects them. A trial that
removed both restrictions failed the real VM HTTP async-route check during
`__vj_init` with `TYPE_ERROR (Cannot get field from non-object) at
__vj_init:562`. It passed the VM unit suite but did not reach listener
readiness. The trial is reverted. This failure is evidence that the current
fixed-frame entry does not preserve the complete activation contract; it is not
evidence that baseline compilation is inherently incompatible with async code.

## Cross-runtime evidence and design inference

- V8's async-function object retains the function/context, promise, continuation
  state, and parameters/registers. Await uses resume closures to settle the
  same activation. This supports one heap-visible activation identity across
  suspension. See the [V8 async-function builtin](https://github.com/v8/v8/blob/main/src/builtins/builtins-async-function-gen.cc).
- Rust lowers async functions to futures with state specific to await points.
  When polling returns `Pending`, the future retains that state and is polled
  again after a wake. This makes suspension and resumption explicit at the
  generated state-machine boundary. See the [Rust Reference on await](https://doc.rust-lang.org/reference/expressions/await-expr.html) and
  [async blocks](https://doc.rust-lang.org/reference/expressions/block-expr.html).
- Go and JVM virtual threads preserve logical execution stacks while a task is
  parked and scheduled later. Their stack models support stackful execution,
  but bring scheduler, stack scanning, pinning, and tooling costs. VJ should not
  copy that model without evidence that stackful continuations outperform its
  current heap-frame design. See [Go runtime preemption](https://go.dev/src/runtime/preempt.go) and [JEP 444](https://openjdk.org/jeps/444).
- LuaJIT describes its VM as fully resumable, including yielding across
  protected-call contexts. This reinforces that resumability is a VM-wide
  execution contract, not merely a JIT entry option. See [LuaJIT extensions](https://github.com/LuaJIT/LuaJIT/blob/v2.1/doc/extensions.html).

The design inference is that VJ should keep its compact heap-resident async
state machine, but make it the sole public boundary for all tiers. Each tier
must run only until a defined activation event and return that event to the
owner. This adapts the state ownership shared by V8 and Rust without assuming
that VJ should adopt Go or JVM stackful scheduling.

## Required activation record

One record must own or identify:

1. VM and task identity, generation, and lifecycle state;
2. immutable function/module identity and the selected code version;
3. current bytecode position or continuation state identifier;
4. live locals and operand values, with a precise GC root map;
5. the pending awaitable and exactly one tagged result/error delivery slot;
6. pending exception/unwind state and the terminal promise/result owner;
7. request/response context whose lifetime is explicitly attached to the task;
8. cancellation and shutdown state, with one terminal transition.

The record may refer to a tier-specific frame while running, but only the
activation owner may publish a suspension snapshot or schedule its resumption.
Native IO resources, listeners, and allocator ownership remain outside the
serializable compiler/startup image.

## Current VJ lifecycle and measured overcapture

The current path has one task record, but the continuation's storage boundary
is still a copy of a VM stack interval:

1. `vj_vm_call_value` records the outer frame depth and stack top as the task's
   park base before entering the closure. Async wrappers and await helpers then
   execute as frames above that base.
2. `vm_task_park_active_call` scans those frames for the user async function,
   copies every value slot from the task base to the current stack top, and
   copies every call-frame descriptor above the base. It materializes some
   scalar JIT roots into tagged values, closes upvalues that point into the
   departing stack slice, captures the exception/defer chains, and truncates
   the VM stack to the task base. `vm_task_mark_parked_roots` later marks every
   copied value in the parked vector.
3. `vm_task_resume_await` waits for the completed future and calls
   `vm_task_restore_park`. Restore validates the stored frames, then restores
   only the frame prefix through the user async continuation owner and the
   value prefix up to the next frame's slot offset. Frames above the async
   owner are therefore copied at park but not reinstated at resume.
4. The await result or rejection is delivered at the owner's resume boundary.
   The continuation tier can complete, deopt, or fall back to the interpreter;
   a later await captures another snapshot. Terminal completion settles the
   task promise and releases the parked vectors.

For the ordinary metadata diagnostic, every park copied an average of three
frame records while resume reconstructed two. The one-record-per-park
difference is consistent with an await/helper frame above the user continuation
owner. Park copied 4.0 more value slots per suspension than restore copied.
Those trailing records and slots are not reconstructed by the current restore
algorithm, while `vm_task_mark_parked_roots` still scans all parked values.
This is the first concrete candidate for removing work at the representation
boundary. It is not yet safe to discard: audit whether the helper's promise,
exception/defer state, or closed-upvalue values are still semantically owned by
the suspended activation, and add a precise compiler liveness/root map before
choosing the smaller snapshot.

The emitted `BCAsyncResumePoint` currently records the function, suspend and
resume offsets, stack depth, and local count. It has no live-slot bitmap or
per-resume GC root map. That is the direct compiler/runtime gap preventing VJ
from distinguishing live async state from conservatively copied frame state.
Any liveness metadata must also cover lower frames restored as part of the
activation's return path, preserve captured upvalues, and keep exception/defer
frame depths consistent. The runtime cannot infer this from the async owner's
resume point alone.

The same diagnostic records one vector capacity growth for values and one for
frames per park. The aggregate timer around parked-value assignment, parked
frame descriptor capture/resume-map selection, value restore, and frame restore
was 12.655 ms against 3,540 ms process CPU. Those measured operations account
for only about 0.36% of the diagnostic run's CPU and omit owner scanning,
upvalue closing, and GC root marking. Therefore snapshot storage is not the
next performance optimization: no rewrite is justified by a less than 0.4%
observed cost. The evidence should guide future correctness and memory work,
while request CPU work moves to the more expensive measured execution path.

The per-park buffer growth count also confirms repeated allocation in this
workload, but allocation count alone does not establish meaningful CPU cost.
Each `VjVMTaskCall` retains vector capacity only for its own lifetime; changing
that ownership model would require independent evidence that allocation itself
is costly.

## Tier-entry protocol

Every tier entry used by async code must implement the same logical outcome:

```text
Completed(value)
Suspended(awaitable, live_state, resume_state)
Threw(error, unwind_state)
Cancelled(reason)
Unsupported(reason)
```

`Unsupported` is a pre-entry refusal. It must not run guest side effects. Once
execution begins, deoptimization must restore the exact live state and resume
at the exact bytecode position without replay. `Suspended` transfers a verified
live-state snapshot to the existing activation owner exactly once. Fulfillment
or rejection writes into the designated result/error slot, validates the
activation generation, then schedules that owner. The result slot remains
tagged unless its value representation is known before compilation.

The baseline tier may not be enabled for async prefixes by deleting a guard.
First, its entry adapter must prove that `__vj_init` and an actual async handler
can enter baseline, suspend, resume, and settle under the protocol above. The
optimized native ABI remains synchronous until it has the same protocol; a
native entry must never consume or hide a suspension state.

## Required implementation order

1. Map the current activation lifecycle from async wrapper call through task
   creation, first interpreter entry, park, continuation compilation, resume,
   exception, cancellation, and settlement. Name every owner and state
   transition in one diagram.
2. Reproduce the `__vj_init:562` failure with bytecode offset, opcode, source
   line, function identity, activation generation, and live frame shape. Keep
   diagnostics out of timed runs.
3. Compare current VJ state against the required record above. Decide whether
   the defect is activation construction, fixed-frame representation, task
   context, or state transfer. Do not choose a tier-policy change until the
   failing invariant has a source-level explanation.
4. Specify one tier-neutral activation transition API and ownership rules.
   Review how baseline execution returns at await, how deoptimization restores
   state, and how Promise fulfillment/rejection, cancellation, GC, and HTTP
   response ownership cross the same boundary.
5. Add focused VM tests for completion, two awaits, rejection, cancellation,
   forced GC while parked, stale generation, deopt before/after await, and
   exactly-once settlement. Add source-level VM/native HTTP tests for
   `__vj_init`, header reads before and after await, response mutation, reject,
   cancel, and shutdown.
6. Run the existing async HTTP integration on cold source and validated warm
   startup-image paths. Verify selected artifact identity and the complete
   response oracle. Do not admit baseline async execution until both pass.
7. Only then run the ordinary default `vj run` benchmark, with tracing disabled,
   and compare counterbalanced Node controls on the same routes, fixture,
   response validation, concurrency, and process lifecycle.

## Non-goals and rejection criteria

- No alternate request handler, prewarm, prepared-only benchmark, route cache,
  or async-specific compatibility path may stand in for the ordinary path.
- No performance claim comes from tier traces, VM unit microbenchmarks, or
  source-compilation work that does not serve the same validated requests.
- Any change that fails the async HTTP contract is rejected even if VM tests
  pass or tier counters show more compiled code.
- Any change that passes correctness but does not improve the repeated ordinary
  benchmark remains correctness work, not a performance win.

## Current status

The representation-mask defect for post-await continuation selection is fixed
and the warm-image trace confirms that those continuations execute. Async
pre-await execution remains interpreter-owned. The direct baseline-entry trial
was rejected by the real HTTP integration and reverted. No baseline async
performance result is accepted. The first pass through steps 1-2 is mapped
above and the ordinary-path diagnostic establishes current frame/value
overcapture. Step 3 remains open: audit precisely which helper roots,
exception/defer entries, upvalues, and compiler liveness facts are needed after
resume. Do not change storage until that audit yields a precise snapshot
contract; then design the activation-owned representation and focused
correctness tests before implementation.

An ordinary warm-image metadata diagnostic now confirms that each suspension
copies a stack slice and frame records into task-owned vectors. In 20,000
requests the process performed 40,004 parks, copied 3.42 million value slots
into parked state and 3.26 million back on resume, and grew each parked vector
once per park. These counters make snapshot representation a concrete design
candidate, but do not establish its CPU share. See the async activation section
in the current VJBlog evidence bundle. Before changing storage, complete steps
1-3 by tracing the current root/liveness invariants and explaining why the
parked vectors cannot yet reuse or narrow storage safely.
