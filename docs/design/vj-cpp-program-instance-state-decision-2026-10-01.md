# C++ Program Instance State and Initialization Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

Decision for the C++ backend comparison. This document describes the required
runtime contract; it does not claim that A, C, D, or E implements it.

## Evidence and root cause

The first ordinary VJBlog request now succeeds through C++ strategy B. Building
and running the same checked source through strategy A fails before user code
executes. Its native program adapter rejects nonempty module-global tables.
Source inspection confirms the same architectural restriction in C (tiered
JIT) and D (trace JIT). E (whole-program AOT) uses the native program adapter
and has the same restriction. B's typed-slot program compiler already consumes
global descriptors and initializer state.

This is one cross-strategy capability gap, not evidence of a C++ code-generation
language limitation or a performance bottleneck. The engines do not share an
owned representation of mutable program state, so each non-B strategy rejects
the real application's checked program before execution.

## Design decision

Separate immutable checked program metadata from mutable per-execution program
state. All five strategies must execute the same entry and generated
initialization functions over one invocation-owned state object. Backend
selection changes instruction execution only; it must not change global
visibility, initialization order, value ownership, or cleanup.

The compiler remains the authority for initialization order. The C++ runtime
must preserve and execute the generated initializer/preparation functions in
their recorded order before the entry function. It must not independently
recompute a second order in each backend. The semantic phase continues to
validate the complete static-import graph before any initializer or user-visible
effect runs.

## Ownership and lifecycle

- A compiled program owns immutable global descriptors, checked type/layout
  identities, and the ordered initializer-function list.
- A `ProgramInstance` is created once for each ordinary execution. It owns the
  mutable global slots and their initialization state, and borrows the same
  `ValueStore` and task owner as that execution.
- The instance outlives initialization, `main`, and any listener or async task
  started by `main`. It is destroyed only after task and host-service shutdown.
- Every heap-valued global remains a collector root. Root publication and
  collection must observe one complete instance snapshot; failed publication
  must leave the previous roots intact.
- Each slot stores a complete tagged `VjValue`, not only payload bits. Loads and
  stores validate the checked slot type, owner arena, and aggregate layout.
  Aggregate writes retain VJ value semantics through the existing checked copy
  operation.
- The current product runner has a single event-loop owner for source-visible
  state. Worker threads may return detached completion data, but may not access
  or mutate instance slots directly.

## Initialization behavior

The instance is allocated before initialization. Slots without an initializer
receive the type's canonical zero/absence value. Generated initialization
functions then run once, in the order carried by the checked program. An
initializer failure aborts entry execution and is surfaced through the normal
runtime error path. Cyclic or otherwise invalid source initialization remains a
static-checking concern; the runtime must not silently substitute an order.

## Mature implementation comparison

Go specifies package-level dependency ordering, runs imported packages before
importers, and completes initialization before `main`. The useful mechanism for
VJ is the explicit initialization phase and ordered dependency result; Go's
package-variable dependency algorithm should not be duplicated in the C++
backends. [Go specification: initialization and execution](https://go.dev/ref/spec#Program_initialization_and_execution).

ECMAScript modules separate linking from evaluation and evaluate the module
dependency graph before the importing module's body. This supports keeping VJ's
checked module graph and executable initialization phase explicit rather than
rebuilding module state on each backend call. [Node.js ECMAScript modules](https://nodejs.org/api/esm.html).

Rust `static` values have program lifetime, and their initializers are constant
expressions evaluated at compile time. That model is useful for immutable
storage, but it does not replace VJ's runtime-generated initialization
functions. [Rust Reference: static items](https://doc.rust-lang.org/reference/items/static-items.html).

## Migration and acceptance

1. Add an owned C++ `ProgramInstance` boundary and validate its descriptor and
   slot access independently of execution strategy.
2. Route B through the shared state owner without changing its observed source
   semantics; add focused tests for zero-initialized, initialized, mutable,
   heap-valued, and invalid-layout slots, plus initialization failure ordering.
3. Integrate A/E native code with checked global-slot load/store and the same
   ordered preparation entry; do not report success until ordinary VJBlog
   startup reaches a valid `/health` response.
4. Integrate C and D with the same owner and lifecycle, then run identical
   ordinary source and endpoint contracts through A-E.
5. Only after all five strategies pass the same correctness contract, run the
   paired, equivalent Node.js benchmark. Global-state support alone is not a
   performance result.

Required invariants: no cross-instance state leakage; initializer order is
identical across strategies; initialization happens once before `main`; no
response is counted before status, headers, and body validation; all metrics
remain Unknown until repeated equivalent measurements exist.

## Additional compatibility blocker found in A

The global-state rejection is not the only capability gap for the representative
application. `vjblog/api.vj` declares `async func main()` at line 186, while the
native baseline validator rejects every asynchronous function at
`engine/cpp/src/native_program.cpp` line 121. Therefore, removing the global
check or wiring `ProgramInstance` into native globals cannot make A run this
application. Any A/E claim of application equivalence requires an explicit
async/task execution design that preserves the checked suspension and host
completion semantics. This is recorded as a separate blocker so the work does
not stop after making the first rejection disappear.

## Cross-strategy async execution boundary

The five-flag application probe shows that async execution is owned by B's
product branch today. `cpp_product_runner.cpp` constructs and drives
`vj_cpp_task_scheduler_*` only in the typed-slot branch. That scheduler stores
`TypedSlotProgram` and directly calls typed-slot execution-step functions from
its runnable-task loop. A and E invoke the synchronous native program entry;
C's tiered entry rejects module state and async functions; D's trace program
entry rejects global and initializer tables. Consequently, the five build flags
currently select backends with different language capabilities, so they are
not yet comparable as complete application engines.

The next architecture boundary is a strategy-independent task scheduler over a
small execution vtable. A compiled strategy supplies root and child execution
creation, one resumable execution step, resume-value delivery, and destruction.
The scheduler retains ownership of Task identity, runnable/waiting/settled
states, await links, external host Tasks, and lifecycle. `ProgramInstance` and
checked layouts remain invocation-owned and are shared with every execution
created by the scheduler. No strategy may create a parallel event loop or
recompute initialization order.

Each existing C++ strategy can then use the same async coordinator while
providing distinct synchronous execution:

| Strategy | Execution work selected by its flag |
| --- | --- |
| A | Compile supported synchronous functions to LLVM baseline code; keep async suspension and host completion in the shared scheduler. |
| B | Execute checked CFG with typed slots. |
| C | Interpret initially and tier eligible synchronous functions to LLVM. |
| D | Execute hot traces for eligible synchronous regions. |
| E | Emit AOT code for eligible synchronous functions while the shared scheduler owns async state. |

This preserves distinct backend behavior without requiring five independent
Task systems. The required architecture is still a backend-neutral scheduler
and execution vtable. It must not be considered complete merely because all
flags can currently enter B's typed-slot scheduler.

This boundary follows the mechanism used by Node.js: one event loop runs small
JavaScript callbacks and coordinates nonblocking I/O, while a separate worker
pool handles operations that must block or consume substantial CPU. VJ already
has an owner-thread event loop and bounded native workers, so the transferable
idea is separation of scheduler ownership from execution strategy, not a copy
of Node's callback API. [Node.js event-loop and worker-pool design](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop).

Go's runtime separates runnable goroutines, OS threads, and execution resources,
and its network poller returns ready goroutines to the scheduler. For VJ, the
useful lesson is to publish readiness to one execution owner rather than let
I/O callbacks mutate language frames. Go's M/P/G parallel scheduler is not a
direct requirement for VJ's current single-owner source state. [Go runtime
scheduler design](https://go.dev/src/runtime/HACKING), [Go network
poller](https://go.dev/src/runtime/netpoll.go).

The added indirection cost should be one strategy step callback per scheduler
quantum, not one callback per VJ instruction. A fixed function-pointer table
avoids per-step heap allocation; representative benchmarks must determine
whether the remaining dispatch cost is material. The acceptance gate remains
the complete VJBlog route contract across all five flags before any performance
comparison.

## Synchronous strategy-call ABI checkpoint

The C++ checked-program ABI now includes an optional
`VjCppDirectFunctionCallFn`. The typed-slot executor invokes it only for a
synchronous, non-closure direct call and passes checked tagged arguments, the
active root snapshot, the invocation `ProgramInstance`, and arena identities.
A strategy can decline with `VJ_CPP_STATUS_FALLBACK`; the interpreter then
executes the original checked CFG call. A successful strategy result is checked
against the callee's declared scalar type and current arena before it is
published to the caller frame. The callback/context is installed before any
execution begins and is immutable during scheduler activity.

The product runner now compiles the typed-slot Task scheduler and its host
services for all five C++ build flags. A, C, D and E install their own
per-function strategy callback for eligible synchronous scalar direct calls:
A compiles with the native baseline backend on first call, C uses the tiered
JIT, D uses the trace-JIT executor, and E emits and loads AOT objects before
the entry Task starts. Unsupported functions return to checked typed-slot CFG.
B uses checked typed-slot CFG for all language functions. Each strategy-call
implementation has a focused C++ test; the E test also covers object compile,
load, execution, and destruction.

The repeatable route probe
`scripts/benchmarks/probe_cpp_strategy_routes.py` now passes on all five
ordinary `vj-compiler run vjblog/api.vj` builds. `/health`, `/api/posts`, and
`/api/metadata` return identical validated status, headers, byte counts, and
body hashes across the flags. Evidence is recorded in
`docs/plan/evidence/cpp-five-strategy-shared-scheduler-correctness-2026-10-01.json`.

This is not yet the selected final architecture. `CppTaskScheduler` still
stores `TypedSlotProgram` and calls typed-slot execution-step functions
directly; the task coordinator has not been extracted behind the strategy
vtable. Also, the representative application may execute few or no eligible
pure-scalar calls, so this capability checkpoint does not establish meaningful
backend coverage or performance improvement. ReleaseFast three-route Node
comparisons are now recorded for A-E in
`docs/plan/vj-mainstream-performance-scoreboard-2026-09-26.md`; they are
diagnostic-slice results only. Existing Debug coverage evidence confirms A/C/D
do not execute an alternate backend on these routes, and E compiles an eligible
helper that the routes do not call. The next C++ work is to widen backend
eligibility for the real synchronous String/runtime-helper call shapes, then
repeat the interleaved A-E comparison. Full-route parity, meaningful JIT/AOT
route coverage, warm-artifact startup/runtime, and complete-application Node
ratios remain unqualified.
