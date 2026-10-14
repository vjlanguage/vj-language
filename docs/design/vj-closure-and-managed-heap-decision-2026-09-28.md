# Closure and Managed Heap Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Closure semantics, the managed-heap ownership boundary, and the synchronous activation-stack design are selected. Name resolution publishes precise capture sets keyed by closure spans and `LocalBindingId`, including nested forwarding and unused-binding elimination. Body analysis checks lambdas against an expected function type, including parameter annotations, capture references, and expression/block results. Typed HIR and CFG represent closure code identity, bodies, and ordered capture layouts with value versus shared-cell modes. Synchronous closure creation, invocation, escaping lifetime, shared mutation, heap tracing, and closure-allocation safepoints are implemented in the replacement engine and covered by focused tests. Synchronous host retention and later owner-thread invocation are implemented; async closure suspension remains unimplemented. Loop-iteration capture values are distinct and covered by a runtime test. This decision is driven by the fixed VJBlog workload, whose route factory returns a closure that captures configuration. It supersedes any value-ABI or memory-manager candidate that would make closure values non-escaping or snapshot mutable bindings.

The engine now provides `ManagedHeap<T>`, a non-moving arena with stable,
generation-checked handles and caller-supplied root/edge enumeration. Its
iterative full mark/sweep pass reclaims unreachable cycles. This is the
correctness baseline selected for the current single-owner interpreter; it
does not copy Go's concurrent marking or write barriers, which would add
concurrency machinery without a concurrent VJ mutator. Lua's mark/sweep
collector provides the simpler model. Full synchronous collection has a
pause-cost tradeoff; thresholds and incremental/generational policies remain
subject to representative allocation and latency evidence. Runtime values and interpreter roots now connect to the heap, and closure/cell
cycles are covered by integration tests.

## Workload evidence

The replacement parser accepts function literals and arrow functions, and the
name resolver resolves their lexical references. The body checker now checks
contextually typed lambdas and typed HIR lowers them into explicit closure
code/capture records. Synchronous closure construction and invocation now use managed environments,
removing the basic execution blocker for
`vjblog/src/api/handlers.vj::postsListWithDbUrl`, which returns an arrow
function capturing `dbUrl`. The actual VJBlog route factory has not yet been
executed through this path, and the ordinary replacement launcher is not
integrated; application compatibility and performance remain unknown.

## Language and value semantics

1. Named functions and closures are both first-class callable values with a
   checked function signature.
2. A closure captures the lexical bindings it reads, identified by resolved
   `LocalBindingId`, not by source spelling or a copied whole frame.
3. Captures observe the current value of the binding. Closures that capture the
   same mutable binding share that binding; mutations are visible to all of
   them and to the creating function while it remains active.
4. Captured bindings remain alive while reachable closures refer to them, even
   after the creating function returns. Captures are precise: unused locals
   are not retained.
5. Each `for-in` iteration introduces a distinct binding instance. A closure
   created in one iteration retains that iteration's binding rather than the
   loop's later value.
6. Nested closures forward an outer capture through their enclosing closure
   environment when required. Function values do not implicitly capture
   module globals; globals remain resolved declaration references.
7. Closure calls use the ordinary checked call path. Async closures create hot
   tasks and inherit the active cancellation scope like named async functions.

These rules match the lexical-binding model of the fixed Node comparison and
Go's specified function-literal behavior. They do not adopt Rust's borrow
checker or closure traits. The language has shared values and cooperative
single-owner execution today; any later cross-thread callable contract must
state how captured mutable state is isolated or synchronized.

## Capture analysis boundary

`ModuleNameResolution::closure_captures` maps each function-expression source
span to a sorted, deduplicated list of captured `LocalBindingId`s. Module and
prelude bindings are not captures. A nested closure that references a binding
owned by an outer function forwards that binding through every intervening
closure environment; a binding owned by an enclosing closure is captured only
by deeper closures. Unused bindings are omitted. The current analyzer has
correctness tests for lexical shadowing, nested forwarding, and unused locals.
The resolver currently records one lexical binding identity for the loop
variable. Because the binding is immutable, closure construction captures its
current value; tests verify that closures created on separate iterations retain
separate values without allocating mutable cells.

These facts lower to typed HIR as `ClosureCodeId(module, span)` plus an ordered
capture layout. Immutable bindings use value capture; mutable bindings use a
shared-cell capture mode. HIR also owns the lambda's typed parameters and body.
Lambdas without an expected function type remain rejected; inference from a
lambda body has not been selected or implemented. Synchronous closure bodies
now lower to CFG and execute through the ordinary interpreter dispatcher.

## Runtime and compiler boundary

The target runtime callable representation is `code identity + environment
handle`. Named functions use an empty environment. Typed HIR gives each
closure a module/span code identity and an ordered capture layout. Capture
analysis uses resolved binding IDs and produces explicit capture facts; later
phases do not rescan source names. The HIR construction node is in place, but
CFG must not emit or execute it until a managed environment ABI can read those
slots and preserve capture lifetime. Closure bodies use environment slots for
captured bindings and normal frame slots for parameters and uncaptured locals.

Captured mutable bindings live in managed cells. Multiple closures point to
the same cell. Escaping closure environments and cells can form cycles, so
reference counting alone is not a complete lifetime strategy. The runtime must
provide cycle-safe managed ownership with arena-scoped stable handles; raw heap
pointers must not escape a collection boundary. Explicit host roots for
callables remain to be designed and implemented.
The selected baseline collector is full mark/sweep over stable non-moving
slots. Incremental/generational policies, movement, scheduling, and root-scan
cost remain open until the equivalent workload supplies allocation, pause,
latency, CPU, and memory evidence. Collection must run at safe points where
the scheduler owner can enumerate every root.

The initial root set must include module globals, every active synchronous
frame, suspended task frames, task results and wait edges, queued work,
runtime-retained host values, and explicit roots registered by hosts. The
interpreter now stores suspended synchronous callers in its `active_callers`
activation vector; the currently executing frame is passed directly through
the dispatcher. A shared root visitor enumerates both sources, globals,
reachable task contents, task-arena roots, and registered task handles without
copying caller frames. Runtime collection uses this visitor to discover
closure/cell handles and reclaim unreachable cycles, including before a
closure allocation that may reach the live-object threshold. The host callback
context and interpreter owner expose balanced closure
retention, release, and owner-thread invocation APIs.

## Mature mechanisms and tradeoffs

- Go represents a function value as code plus a closure environment and
  specifies that surrounding variables are shared and live while accessible.
  Its collector and compiler escape analysis support this lifetime model. VJ
  adopts code-plus-environment and shared lexical bindings; it does not assume
  Go's concurrent collector is necessary for the current single-owner runtime.
  Go's `directClosureCall` rewrite can pass captures as hidden arguments for an
  immediately invoked literal, avoiding closure-object allocation. VJ should
  consider that only after one closure ABI is correct and profiles show those
  allocations matter; it is not a separate execution path or a current
  optimization decision.
- Rust closure capture analysis distinguishes reference and by-value capture
  and can capture only the places used. Its borrowing guarantees depend on the
  Rust type and lifetime system, which VJ does not have. VJ adopts precise
  capture sets, while its managed heap owns escaping captured cells.
- Swift closures likewise carry lexical context and support function values as
  callback parameters. Swift's isolation and sendability rules do not transfer
  automatically to VJ; concurrent invocation remains outside the current
  runtime contract.
- A tracing heap can reclaim closure/cell cycles. A non-moving collector keeps
  stable handles and avoids rewriting references, but scanning pauses and
  per-allocation metadata may cost more than reference counting on acyclic
  workloads. The current single-owner runtime uses full mark/sweep at instruction
  safepoints; concurrent barriers, generational tuning, and movement remain
  unselected because the equivalent workload has not established their benefit.
  Measure allocation rate, pause time, request tail latency, CPU per response,
  and memory before tuning.

Sources: [Go function literals and closures](https://go.dev/ref/spec#Function_literals),
[Go closure ABI](https://go.dev/src/cmd/compile/abi-internal),
[Go closure lowering](https://go.dev/src/cmd/compile/internal/walk/closure.go),
[Rust closure expressions and capture modes](https://doc.rust-lang.org/reference/expressions/closure-expr.html),
[Swift closure values](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/guidedtour/).

## Invariants and failure modes

- Each closure's capture layout matches its code identity exactly; corrupt or
  foreign environments fail with a runtime error before executing the body.
- A local is promoted to a shared cell before any closure can observe it.
- Assignment and reads of a captured binding use the same cell in every
  activation that owns or captures it.
- Every heap reference is either reachable from a traced root or reclaimable;
  generation checks reject stale handles after slot reuse.
- Host code retaining a callable must register an explicit runtime root and
  release it exactly once. Unregistered retained callables are invalid.
- Allocation failure is reported; it never substitutes an empty environment
  or drops captures.
- Captures remain valid across suspension, cancellation, return, and recursive
  calls. Cancellation releases frame roots only after task settlement.

## Migration and acceptance gates

1. **Implemented:** precise lexical capture facts, expected-type lambda
   checking, typed HIR and CFG closure bodies, synchronous invocation,
   escaping environments, value captures, and shared mutable cells pass the
   engine suite.
2. **Implemented for interpreter-owned roots:** stable generational heap
   handles, iterative graph tracing from frames, globals, tasks, and heap
   objects, closure-allocation safepoints, and preservation/reclamation of
   closure-cell cycles pass focused tests.
3. **Implemented:** immutable loop bindings are captured by value; a runtime
   test verifies closures created in separate iterations retain separate values.
4. Implement and test async closure suspension, cancellation, nested runtime
   invocation, and recursive closure graphs.
5. **Implemented:** host callbacks can retain and release closure roots, and the
   interpreter owner can invoke retained closures with checked arguments. Tests
   cover callback registration, collection, invocation, and stale handles.
6. Execute the actual VJBlog route factory through the replacement product
   path. Validate status, body, headers, lifecycle, and callback behavior
   against Node.
7. Only after equivalence passes, run the same interleaved cold-source and
   validated-artifact benchmark. Report closure and heap allocation costs as
   part of the ordinary product path.

Synchronous closure execution, host-rooted callback lifetime, and
interpreter-rooted cycle collection have implementation evidence and pass all
134 engine tests. Async closure semantics, end-to-end equivalence, and all
performance gates remain incomplete or unknown.

## Synchronous activation ownership decision

Synchronous VJ calls run through an explicit activation stack owned by the
interpreter. Suspended caller activations own their function identity, mutable
execution frame, result destination, and source location. The VM dispatch loop
advances the current frame directly. A synchronous user call pushes the
caller; returning pops it and writes the result into the caller; errors unwind
the stack while preserving the original runtime error. Async calls continue
to create task records, and a suspended async activation remains owned by its
task record. The active caller vector and current-frame parameter together
expose the full synchronous call chain, and the shared collector root visitor traces those frames.

The active caller vector plus the direct current-frame parameter are the
authoritative set of active synchronous frames. No VM caller frame is copied
merely to keep it visible, and no pointer into the growable activation vector
may survive a push. The recursive VM-to-VM `invoke`/`execute_function` path
has been removed. Call-depth policy is enforced against activation depth with
a reported VJ error.

This adopts Lua's per-thread VM stack and `CallInfo` chain as the closest
mechanism: the VM owns call state explicitly, so calls, suspension, errors,
and stack inspection share one state model. VJ does not copy Lua's C stack,
value stack layout, long-jump error handling, or collector. Go's GC design
reinforces the root requirement: stack roots must be discoverable with
compiler/runtime metadata rather than hidden in unobservable host-language
recursion. VJ's explicit activation records provide that ownership boundary;
the collector and exact root-liveness policy remain workload-gated.

The main cost is dispatch and activation management on every synchronous user
call. It must be measured on the fixed application and call-heavy workloads.
The design is accepted because it gives one enumerable owner and avoids
per-call copying of every caller local; if the measured dispatch cost is
material, optimize the activation representation without restoring recursive
VM execution or a second call path.

Sources: [Lua 5.4 `lua_State` and call-state ownership](https://www.lua.org/source/5.4/lstate.h.html),
[Lua 5.4 stack and call management](https://www.lua.org/source/5.4/ldo.c.html),
[Go stack root tracing](https://go.dev/src/runtime/mgcstack.go).
