# Preserve native tier state across rooted continuation

## Baseline and owning defect

Producer9663cd05 passed the complete product suite and three unchanged service
rounds. Ten of twelve checked-attempt means improved, but source/program worker
increased358 to377. Exact retained function counters show executeOrNull gaining40
checked attempts and queryOrNull gaining20 while borrowed native attempts charge
zero work. AOT worker stays fully native. CPU and timing effects are unknown.

Source/profile review confirms a state-transfer defect. run_native_machine_call
selects available native code with cold publication allowed, creates an
authenticated child and sets tier_decided=true, but leaves use_native=false.
Borrowed managed-local helpers legitimately decline and preserve that child at
its exact cursor. Rooted advance then skips fresh-entry admission and reapplies
the non-AOT cold threshold. An already-entered native activation is treated as
if native execution had never been selected.

## Design comparison and boundaries

[V8 Sparkplug](https://v8.dev/blog/sparkplug) preserves interpreter-compatible
activation state across tier transitions and delegates semantic work to shared
builtins. Apply that state-preservation principle to the existing VJ owner.
Carry the selected native/baseline/JIT/optimized state into the surviving child;
do not relax global cold thresholds, extend borrowed-kernel eligibility or add
another admission cache/runtime. A native helper decline is a recoverable
ownership transition; true deoptimization and invalidation retain their owners.

## Invariants before implementation

* State derives from the actual immutable code/catalog selected and compiled
  before child entry. The same checked body, frame, roots and package generation
  remain pinned. No managed value representation or native frame ABI changes.
* Preserve block, instruction, predecessor, entered state, remaining budget,
  pending child edges and the no-suffix-on-activation rule exactly.
* Entry feedback is recorded once by the existing borrowed-entry path; resuming
  the same activation must not manufacture another invocation sample.
* Rooted continuation still checks publication/feedback epochs and existing
  fallback sites. Unsupported operations execute checked once and may reenter a
  supported suffix. Retired code and genuine failures keep existing behavior.
* Terminal Return retires the child as before. Yield, Handoff and Continue retain
  the tier decision along with the child. Cancellation, GC and shutdown retain
  their existing frame/environment owners and quiescent collection boundary.
* Change only the selected child's execution flags. Cold unrelated functions,
  global promotion thresholds, async producer ownership and other ISAs are not
  requalified by this Linux x86 acquisition.

The existing scheduler thread exclusively owns these activation flags. Background
compilers publish immutable code through the tier owner's existing atomic/epoch
protocol and never mutate the child Execution. Flags retain a decision, not a
machine-code pointer; rooted continuation reacquires live code through the owner.
Retired/unavailable catalogs therefore retain the checked fallback lifetime.

## Acceptance

Strengthen the real managed return/capture fixture: promote only its caller,
leave callees cold, consume strings and captures, collect jointly and cancel a
partial callee. Runtime/image with one-step/large quantum must have no checked
operation fallback for these fully supported bodies. First establish RED on the
current owner. Existing partial cursor/PHI, exact quantum, host effect, failure,
promotion/invalidation and complete product tests must pass after repair.

Then freeze producer/source/test identities. Run three unchanged source/program/
AOT coordinated GC-stressed service rounds against the preceding9663cd05 inputs.
Verify source/oracle identity, all responses/effects and process retirement. Keep
native charged quantum separate from checked attempts. Resolve the worker's
checked-counter regression without claiming unmeasured CPU/speedup. Retain all
evidence within256MiB with a224MiB live stop threshold and32MiB retirement reserve.
Complete current correctness is still required before new Node comparisons.
