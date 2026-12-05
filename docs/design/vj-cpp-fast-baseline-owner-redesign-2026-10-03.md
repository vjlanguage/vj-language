# Fast baseline compiler owner redesign

Status: native-baseline owner implemented; explicit admission-state correction and
ordinary-source qualification pass. See the
[current results, retained AOT failure and evidence limits](vj-cpp-baseline-admission-state-results-2026-10-03.md).
Rust is outside this change. This decision follows the admitted six-process
[worker cost evidence](../plan/evidence/cpp-native-worker-phases-2026-10-03/README.md) (unavailable).

## Confirmed cost and limits

The scalar compiler's nested LLVM object backend consumes 73.853--98.490 ms
of thread CPU, or 83.714--85.182% of its enclosing compilation units. Its parent
materialization phase consumes 79.001--105.785 ms, including that backend,
target setup, linking, lookup and nested observer output. Parent and child
durations must not be summed. Validation and root analysis together account
for only 0.709--0.852% of parent CPU.

The generated modules contain 33,771--41,202 LLVM instructions for
1,031--1,470 newly emitted checked body instructions: a per-process ratio of
28.029--32.756. This includes wrappers and runtime scaffolding, not just body
instructions. Supplied functions include already installed dependencies; do
not mistake supplied counts for newly compiled bodies. Admission varies with
timing, so these processes are not equal-compiler-work before/after controls.

This proves where this compiler spends CPU. It does not establish that compiler
contention caused the predecessor's failed request-tail round, or predict an
application speedup. The older 75 ms generic-IR source pipeline is already gone.
Complete semantic checking remains necessary before user effects. The most
recent native-baseline source-startup cohort passes its fixed VJBlog contract.
The five-policy cohort retains an unresolved AOT startup failure; broader
workloads, valid artifacts and complete lifetime resources remain open.

## Mechanism comparison

| Option | Assessment |
| --- | --- |
| Skip installed functions during validation/root analysis | Cannot explain the major cost; unauthenticated C ABI programs still need validation. Useful cleanup only after a canonical checked owner exists. |
| Keep LLVM at the first native tier and reduce wrappers/IR | Could reduce expansion, but still pays the general target pipeline. Preserve as a measured alternative, not the default architecture. |
| Direct checked-function baseline with interpreter-compatible frames | Selected direction. Reuses validated checked facts and the existing direct continuation emitter; removes LLVM IR and general instruction selection from the first native tier. |
| Move LLVM earlier, change hot thresholds or defer all compilation | Changes when cost is paid and can disguise short-load results. Does not remove the owning cost. Not selected. |

[V8 Sparkplug](https://v8.dev/blog/sparkplug) directly emits machine code from
already processed bytecode and uses interpreter-compatible frames. Its
[baseline compiler source](https://raw.githubusercontent.com/v8/v8/main/src/baseline/baseline-compiler.h)
keeps explicit bytecode/frame/code-position owners. Apply the separation of fast
baseline and optimizing tier, not JavaScript semantics or V8 constants.
[LLVM 18 SimpleCompiler](https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-18.1.8/llvm/lib/ExecutionEngine/Orc/CompileUtils.cpp)
runs the target pass manager even in the present fast-policy route; disabling
high-level optimization is not equivalent to a direct baseline emitter.

## Component boundaries and invariants

1. One immutable checked program owns declaration identities, typed functions,
   state layout, liveness, source positions and root metadata. Complete checking
   of all static imports and uncalled bodies precedes initialization or main.
   External C ABI inputs retain an explicit validation boundary.
2. The first native tier reads canonical checked functions, not a recursively
   copied/remapped `StrategyProgramSubset`. A function declaration retains one
   baseline code identity. Dependencies refer to canonical identities.
3. The fast emitter and interpreter borrow the same activation fields:
   values, locals, initialization flags, captured cells and canonical cursor.
   No native scalar ABI reinterpretation or second shadow activation is allowed.
   Current continuation entries are not scalar `NativeCodegenProgram::Entry`;
   they must never be cast or inserted into its entry table.
4. The runtime owner retains stack growth, direct/indirect calls, exceptions,
   cancellation, globals, host boundaries, task settlement and resource release.
   Compiled code publishes the exact cursor before returning a named boundary.
   GC enumerates the canonical frame; host work cannot leave unrooted temporaries.
5. One serialized compiler owner borrows immutable checked bodies pinned by the
   program, owns its direct emitter and produces declaration/generation/entry
   completions. It never reads or modifies active activation storage. The runtime
   owns demand counters, admissions and entry-table installation; queue messages
   transfer immutable compilation requests and completed entries, not frames.
   Keep admission policy explicit and measured; changing a threshold is not the
   claimed replacement mechanism. Synchronous bodies must not introduce a new
   main-thread compilation pause merely because emission is cheaper.
6. Baseline code storage outlives every callable entry and borrowed activation.
   Installation is atomic on the runtime owner after the current borrow ends.
   Generation mismatch rejects a completion. Failed emission publishes nothing;
   the same checked interpreter continues with the same logical instruction.
   Shutdown closes admission, cancels queued requests, joins an active compiler
   before releasing checked bodies, and retains all callable code until execution
   and task cleanup finish. Failed allocation/installation is explicit and leaves
   no callable entry pointing into retired storage.
7. LLVM becomes a separate optimizing owner for selected hot synchronous work.
   Its scalar entry and root contracts remain explicit. Transition requires
   checked values, lifetime-safe roots, a valid generation and a safe entry point;
   suspension and active borrowed frames cannot be crossed by a pointer swap.
8. Debugging, profiling, source binding and failure messages follow declaration
   identities and source positions. Cold/warm statistics disclose actual owners.

## Migration and retirement gates

- Establish synchronous canonical-frame conformance for the direct emitter,
  including recursion, indirect/host calls, phi edges, captures, globals, GC
  pressure, errors, cancellation, suspension and lifetime cleanup. AOT's existing
  use is behavioral evidence, not complete proof for this demand-driven policy.
- Replace the native-baseline product's scalar subset admission and worker with
  checked-function baseline admission. Ordinary commands use the selected owner;
  no benchmark-only selector, permanent adapter or hidden prepared path is added.
- Keep the typed interpreter as the semantic reference. Compare all five declared
  products and keep optimizing/trace/AOT policies explicit. Advance tiered baseline
  only after a safe optimizing transition is qualified.
- Pin old/new ordinary products and identical input, response, error and lifecycle
  contracts. Report cold startup, early tails, sustained read/write and CPU-heavy
  telemetry separately. Retain every failed round and per-metric interval.
- Require actual application improvement and semantic coverage before deleting
  the replaced scalar first-tier path. Do not retain it as an alternative native
  baseline after replacement acceptance. Shared optimizing/embedding contracts
  require their own migration; do not delete an owner still required by them.

Expected mechanism: avoid general LLVM lowering/instruction selection and repeated
wrapper generation at the first native tier. The measured compiler cost gives a
component budget, not an application-speedup estimate. Canonical-frame call
boundaries can cost more at runtime than direct scalar calls; measure that tradeoff
before declaring success. Startup effects are unknown and must be measured
separately. The broader performance goal remains active.

## Candidate integration

The native-baseline product now owns `CheckedBaselineCompiler`. One background
thread reads lifetime-pinned canonical `Function` bodies and uses the direct
continuation object emitter. It does not construct scalar program subsets or
LLVM IR for this tier. LLVM MC/object storage remains an implementation dependency;
this is not a claim that the product has no LLVM dependency.

The serialized runtime owns counters, admission, generation checks and callable
entry installation. A fixed 64-slot outstanding budget includes queued, active
and completed work. Admission distinguishes Submitted, Busy, Unavailable and Closed.
Busy work retries after released-capacity progress or on a later function entry.
Thread-start failure is sticky; runtime allocation/thread failure reports once and
retains interpretation. The resource-failure fixture proves 100 correct interpreted
results with one actual failed launch and one runtime message. A readiness bit permits publication between canonical frame borrows even
in CPU-only execution. Shutdown cancels queued jobs and joins an active job before
checked bodies are destroyed; executable storage remains alive through frame
cleanup. Failed emission reports the declaration identity and reason, publishes
no entry, and retains checked interpretation.

Demand is first entry for synchronous functions and entry 64 for asynchronous
functions. The predecessor admitted only scalar-eligible direct synchronous
calls; the candidate also admits canonical synchronous entry points, initializers,
closures and indirect callees. Consequently the before/after control measures
this complete owner replacement, including changed compilation coverage. It is
not an equal-emitted-function comparison or evidence about instruction selection
alone. Demand thresholds are disclosed rather than credited as a speedup.

The ordinary Zig product build and CMake component build both select the new
owner for native-baseline. The scalar `StrategyCallExecutor` is no longer in that
product's production source list or call-binding path. Tiered and trace products
retain their existing explicit optimizing contracts. Shared embedding/native
program APIs still exist and require separate migration; their presence does
not mean the ordinary native-baseline application dispatches through them.

The initial native component cohort passed 64 tests. A fixture migration failure
was retained and corrected: scheduler fixtures require checked result identities
and a fresh callable-validation value owner per scheduler. These checks alone do
not prove that the real application executed generated code. That requires an
ordinary-source census showing synchronous and asynchronous compiled computation,
zero retired scalar calls, and complete compiler publication/shutdown records.
Controlled-environment product builds, component tests and source checks precede
formal application measurements. The initial measured owner generation is
`cpp-checked-frame-baseline-2026-10-03`; initial inherited-environment attempts are
retained separately and are not benchmark admission evidence. The corrected current
generation is `cpp-baseline-admission-state-2026-10-03`, with five controlled builds,
65 native tests and 175 ordinary-source gates. Its fresh source/read/write results
remain scoped to sampled contracts. The AOT scored startup outlier and broader
language, artifact, lifecycle and platform gates remain open.
