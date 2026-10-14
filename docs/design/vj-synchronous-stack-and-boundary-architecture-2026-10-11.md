# VJ Synchronous Stack and Scheduling Boundary Architecture

## Decision

VJ must represent ordinary synchronous calls as nested execution frames on one
logical call stack. A scheduler job is a resumable concurrency unit, not a
function activation record. `CALL_DIRECT` must not enqueue, publish, or retire a
child job when the target is a proven synchronous function.

This is a root-level architecture change. Region inlining remains an optional
optimization after the call ABI is correct; it is not the mechanism that makes
ordinary calls cheap.

## Why the current model is expensive

The current product already keeps a synchronous callee in the same scheduler
job: `ComponentJobFrames::frames_` is a job-local logical stack, and
`enter_admitted_call` does not publish a second scheduler slot. That is a useful
partial migration, but it is not yet a cheap native call ABI.

When baseline native code reaches a synchronous `CALL_DIRECT` that is not
handled by the scalar or linear caller-owned fast paths,
`run_native_direct_call` pushes a managed frame and repeatedly re-enters the
generic `advance` path. That path reconstructs the native context, validates
the cursor and tier state, rebinds helper callbacks, and enters another native
code object. The remaining cost is therefore native re-entry and frame
materialization, not ready-queue scheduling. Removing the scheduler queue
alone cannot solve the measured gap.

Inlining can reduce some calls, but it cannot repair a universal scheduler-call
ABI. Calls that are not inlined still pay the same cost, and every new control
case creates another fragile frame mapping.

## Mature-language principles adopted

### 1. Separate calls from scheduling

A synchronous call is a stack transition with a return program counter and a
known frame descriptor. Scheduling is used only for a job that may be paused,
resumed independently, or moved between workers. The scheduler handles async
functions, suspension, host effects, blocking operations, cancellation, and
shutdown.

This follows the Go split between a goroutine scheduler and the goroutine's
ordinary growable user stack. It also matches JVM and native calling
conventions: a normal call pushes a frame; it does not enter a ready queue.

### 2. Make the frame ABI canonical

Every tier uses one checked call ABI:

- caller frame and callee frame have explicit descriptors;
- arguments and results use typed slots with a fixed ownership rule;
- the return address is a direct continuation in the caller frame;
- failure and cancellation are typed exits, not scheduler-only side channels;
- root maps describe all live references at calls and safe points;
- a frame can be reconstructed for deoptimization without changing semantics.

The interpreter, baseline native tier, optimized native tier, and fallback tier
must implement this ABI. They may use different storage representations, but
not different ownership or lifecycle rules.

### 3. Keep boundaries explicit and rare

A synchronous call may cross a runtime boundary only when one of these is true:

- the function suspends or awaits;
- the function performs an asynchronous or blocking host effect;
- an allocation or safepoint requires runtime cooperation;
- cancellation, shutdown, or failure must leave the current job;
- an indirect target is unresolved or violates the checked call contract;
- optimized code deoptimizes and must reconstruct baseline frames.

A direct, authenticated synchronous call stays on the current job's call stack.

### 4. Treat inlining as an optimization

Inlining is selected by code-size, hotness, and control-flow evidence. It is not
required for correctness and is not the primary way to remove scheduler work.
When inlining is rejected, the canonical direct-call ABI must still be cheap.
V8's deoptimization model is the relevant pattern: optimized code carries enough
metadata to reconstruct logical frames when a guard fails, while normal calls do
not allocate scheduler tasks.

### 5. Use typed exits instead of ad hoc CFG surgery

A function publishes one typed exit carrier with explicit variants such as
`Return`, `Failure`, and `Suspend`. Lowering and optimization validate every
variant before publication. This prevents return normalization from cloning
values into incompatible typed slots and makes failure propagation independent
of the scheduler.

### 6. Apply the non-async lessons from mature runtimes

The synchronous stack follows the same separation used by mature systems:

- Rust and Swift make frame ownership and borrows explicit, so a call does not
  silently clone or transfer a live value.
- Go keeps ordinary calls on a growable goroutine stack and reserves scheduler
  work for goroutine blocking, parking, and wake-up.
- JVM and V8 keep a stable logical frame model across interpreter, baseline,
  optimized, and deoptimized execution; optimization changes representation,
  not call ownership.
- LLVM keeps one canonical control-flow representation and lowers it to several
  code forms instead of maintaining independent semantic interpreters.
- LuaJIT and HotSpot use guarded fast paths with explicit side exits; a failed
  guard returns to a known baseline frame rather than publishing an ad hoc task.
- .NET and Go represent failure, cancellation, and blocking as explicit
  contracts at the runtime boundary, which keeps ordinary value returns cheap.

VJ adopts these as invariants rather than copying implementation details. The
current native linear executor already proves a subset of synchronous bodies in
caller-owned storage. The remaining managed-frame population is now recorded by
target so it can be replaced at the single call-frame owner instead of being
optimized with per-opcode exceptions.

## Target runtime model

```
Worker
  -> Job (one resumable async/concurrency unit)
       -> SyncStack
            -> Frame(main)
                 -> Frame(parse)
                      -> Frame(handler)
```

The worker scheduler owns `Job` objects. The job owns its `SyncStack`. A normal
`CALL_DIRECT` appends a frame to that stack and returns directly into the caller
frame. The current implementation satisfies the ownership part of this rule,
but native execution still re-enters the generic frame executor for a large
subset of calls. The replacement must keep the frame on the same stack while
executing the callee through one authenticated native turn. Only `Suspend`,
`HostEffect`, `Blocked`, `Cancelled`, or `Deopt` returns control to the
scheduler.

The stack may be contiguous, segmented, or growable. The choice is an
implementation detail; the observable contract is one logical stack with cheap
frame push/pop and precise root maps.

## Migration order

1. Define the checked frame descriptor, typed exit carrier, root-map format,
   and ownership/lifetime invariants.
2. Implement a synchronous stack for the interpreter and route one direct-call
   opcode through it without scheduler publication.
3. Add the same ABI to the baseline native tier, then optimized and fallback
   tiers. Keep scheduler entry only at the explicit boundaries above.
4. Move host effects and async suspension to a separate boundary adapter.
5. Implement deoptimization frame reconstruction from the canonical metadata.
6. Re-enable region inlining as an optional optimization and compare it against
   the non-inlined direct-call path.
7. Remove the old child-job path only after all five tiers pass lifecycle,
   failure, cancellation, GC, and shutdown tests.

## Acceptance evidence

Before any Node.js comparison, VJ-only evidence must show:

- synchronous call count equals synchronous frame push count;
- synchronous calls produce zero scheduler handoffs and zero child-job
  publications (the current same-job frame path already satisfies this);
- synchronous native calls do not re-enter the generic `advance` path for each
  callee; native-turn and managed-frame counters must show the replacement call
  ABI directly;
- async and host boundaries still produce exactly one resumable job transition;
- return, failure, cancellation, and deoptimization preserve typed values and
  ownership;
- all five tiers report the same call/exit semantics;
- ordinary source and artifact execution pass the existing product correctness
  gates.

Only after these conditions pass should the fixed equivalent VJ/Node workload be
rerun. The expected improvement is a reduction in handoffs, frame allocations,
argument transfers, and scheduler bookkeeping; the result must be measured,
not assumed.

## Research basis

- Go runtime separates the scheduler's ready-to-run goroutine distribution from
  each goroutine's growable user stack and precise stack safe points.
- V8 uses inlining as an optimization and deoptimization metadata to reconstruct
  logical frames when optimized assumptions fail.
- LLVM and JVM-style calling conventions likewise keep ordinary calls in a
  frame-based execution model and reserve runtime transitions for safepoints,
  exceptions, blocking, or deoptimization.

## Current measured blocker (2026-10-14)

The first ten-round real VJ Blog public-read measurement confirms that the
remaining runtime gap is inside the native admission boundary. The source lane
meets the initial independent floors, but the checked-program artifact lane
falls to 0.480x and 0.496x Node throughput at concurrency 4 and 16. A
component profile collected in a separate diagnostic run recorded zero native
runs, zero native host calls, and more than 210,000 checked instructions for
400 validated requests. Native admission rejected the application graph at
host effects, direct-call edges, and non-boundary operation plans.

The next implementation must therefore provide a resumable native/managed
checkpoint for a synchronous frame. It must preserve the current frame's typed
slots and root map before a host or allocating operation, resume at the exact
instruction after the managed completion, and return failures or cancellation
through the same typed exit carrier. Merely lowering the promotion threshold,
reclassifying host operations, or adding a benchmark selector would be
incorrect: the profile proves that the missing capability is the checkpoint
contract itself.
