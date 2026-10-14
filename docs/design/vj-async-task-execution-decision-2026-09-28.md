# Async Task Semantics and Execution Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Language-level task semantics and state-machine lowering selected. The interpreter implements arena-owned generational task handles, hot async calls, live-slot frame spilling, suspension/resume, shared awaiters, single settlement, failure propagation, a single-owner ready queue, explicit safepoint reclamation of unreachable terminal tasks, host-API parent/child cancellation scopes, and an explicit cancellation pump that detaches and wakes suspended tasks. VJ-level scope syntax and joining, cancellation handlers, automatic host-loop pump/safepoint scheduling, caught failures, production host-I/O adapters, collector integration, and product CLI integration remain incomplete; worker-pool expansion is workload-gated.
Scope: `async` functions, task values, `await`, failure propagation, and cancellation

## Why this is the next boundary

The replacement parser represents `async`, `await`, `throw`, and `try/catch`;
the checker accepts async functions and `await` with checked task/result types,
and lowering preserves suspend/resume points and liveness. VJBlog's route and
database paths use async handlers and multiple awaits. The replacement can run
async functions that await runtime task handles, but the host I/O catalog,
exception handling, and ordinary product integration needed by the selected
server workload are not complete.

## Decision

An `async func f(...) -> T` has a body result type `T`; calling it returns a
hot, shared `Task<T>`. The call begins executing synchronously and continues
until it returns, throws, or reaches its first suspension point. This matches
the observable start behavior of Node async functions used by the current
server workload. A task is not a Rust-style cold future.

`await task` evaluates to the task's fulfilled value. The target semantics
throw a failed task at the await expression for ordinary VJ `try/catch`; caught
failures are not implemented yet, so the current backend settles the awaiting
task as failed. Awaiting an already-settled task continues immediately.
Tasks are shared values: multiple awaiters observe the same single terminal
outcome, as they do with a JavaScript Promise. Awaiting does not consume a task.

Cancellation is cooperative. A cancellation request does not asynchronously
interrupt arbitrary user instructions. The runtime observes cancellation at
control-flow block boundaries, await/resume boundaries, and task completion,
then unwinds the task through the ordinary failure path with a cancellation
error. The host API now provides thread-safe parent/child scopes. Async tasks
and host tasks created under a scope inherit its signal; parent cancellation
reaches child scopes, while cancelling one child scope does not affect its
parent or siblings. Tasks started in an already-cancelled scope are cancelled
before running. Host operations receive the current scope token and remain
responsible for aborting I/O and releasing their own resources.
`Interpreter::process_cancellations` is the explicit owner-thread pump: after
observing a cancellation notification, the embedder calls it to detach waiting
tasks from their dependencies and run them to the cancelled terminal state.
Thus a never-settling host dependency cannot keep a cancelled waiter suspended
forever. Terminal tasks release their continuation frames immediately.
Automatic notification-to-pump integration in a production host loop remains
incomplete. Cancellation of a task handle does not implicitly cancel a shared
task. VJ-level scope syntax, scope joining, and cancellation handlers remain
unimplemented.

## Execution contract

The compiler lowers every async body to an explicit resumable state machine
before execution. Each suspension state records its continuation identity and
the exact locals and temporaries live across that suspension. The replacement
frontend now computes a deterministic control-flow graph and local live-out
sets for each checked async function, then derives typed frame-slot candidates
from locals live across await nodes. Awaited task handles and expression
temporaries remain separate runtime-owned slots. Each await node carries the
checked `Task<T>` and `T` identities directly from body analysis; lowering
does not recover these facts by rescanning source syntax. This analysis is a
lowering input. The interpreter stores the frame in a runtime task record,
spills only live locals and SSA values at suspension, and resumes through the
single-owner ready queue. It consumes the checked, resolved state-machine
contract; it does not redo name or type resolution or introduce a separate
async-only interpreter.

Closure construction reads captured lexical bindings even though those
bindings are encoded in the closure instruction's capture metadata rather than
as SSA operands. Liveness treats every `MakeClosure` capture binding as a local
use. Without that edge, a local used only by a closure created after an
`await` is incorrectly discarded while the enclosing task is parked. A
regression test checks the computed spill set, and an ordinary process test
exercises the full HTTP request → VJ callback → awaited SQLite query → HTTP
response path with a database handle captured after startup awaits.

Runtime tasks have one serialized continuation at a time and one terminal
transition. The interpreter task record owns its result/error, inherited
cancellation scope, and continuation frame. Queued wakeups identify a task by a stable task ID, not by a pointer into
a stack frame that has returned. Suspended values remain strongly owned by the
frame. Duplicate or late settlements do not run a continuation twice or mutate
a terminal task. `collect_unreachable_tasks` traces globals, nested aggregate
values, active task frames, task outcomes, wait edges, ready-queue entries, and
runtime-registered embedder roots. Hosts register each externally retained
handle with `retain_task` and balance it with `release_task`; the collector
owns this counted root registry. It reclaims only unreachable terminal tasks;
generational slots prevent stale task handles from aliasing reused slots. The
embedder must call it at a safepoint. Automatic scheduling of those safepoints
and integration with a language-wide tracing collector remain open. The source
driver also rejects task handles nested in the synchronous entry result because
its interpreter lifetime ends before the result returns to the caller.

Each task handle also carries its owning task-arena identity. Slot and
generation checks alone are insufficient because independent interpreters can
allocate the same slot and generation; an owner check prevents a foreign handle
from settling, retaining, or observing an unrelated task. Rust normally
prevents this class of dangling or cross-owner reference by tying references to
the lifetime of their owner. VJ task IDs are copyable values that can cross a
host boundary, so they cannot rely on a Rust borrow lifetime; the runtime
identity makes the owner check explicit at each handle operation.

Go's collector explicitly queues stack and global roots before marking objects;
the current implementation is visible in the [Go runtime root-marking
source](https://go.dev/src/runtime/mgcmark.go). VJ adopts precise root tracing
for the task subgraph, but does not adopt Go's concurrent collector, stack
maps, or write barriers. The single-owner interpreter can collect only at an
explicit safe point, so it avoids concurrent mutation barriers; the tradeoff
is that embedders must enumerate retained task handles and collection pauses
to scan the live task graph. Collection cost and scheduling frequency remain
unmeasured and must be included in long-running application profiles.

The semantic state machine is independent of scheduler topology. The initial
executor uses one scheduler owner and a ready queue, following Node's event-loop
ownership shape for the current I/O-heavy server target. This keeps task
transitions serialized without locks. Host operations that may block must
execute outside that owner and wake a task by stable runtime handle. Go's G/M/P
scheduler and integrated network poller remain a candidate if equivalent
CPU-heavy application profiles show that VJ needs parallel execution. The
single-owner choice is an implementation starting point, not a performance
conclusion; full-equivalence measurements can replace it. Task-frame layout
and allocation strategy remain open until those measurements exist.

## Mature mechanisms and transfer

- Rust lowers async functions into state machines and advances futures through
  `poll`/`Pending`/wake. This gives VJ a concrete suspension protocol and
  wakeup invariant. Rust futures are normally lazy and single-consumer, so VJ
  does not copy those semantics for its Node-facing hot, shared task contract.
  Rust's coroutine layout pass computes MIR locals live across each suspension
  and saves the union in the coroutine frame. VJ follows the same rule at its
  CFG boundary; because closure captures are explicit metadata in VJ CFG, the
  liveness transfer must add capture bindings as local uses. See the official
  [rustc coroutine transform](https://doc.rust-lang.org/stable/nightly-rustc/rustc_mir_transform/coroutine/index.html)
  and [suspension liveness implementation](https://doc.rust-lang.org/stable/nightly-rustc/src/rustc_mir_transform/coroutine/layout.rs.html).
- Go represents a function value with a closure environment and its compiler's
  escape analysis explicitly propagates captured variables into the closure.
  This confirms captures are data-flow edges with lifetime consequences, not
  merely descriptive metadata. VJ adds that edge to frame liveness and retains
  only captures needed after suspension; it does not adopt Go's heap-escape
  analysis because VJ's closure runtime already owns its environment. See the
  official [Go closure ABI](https://go.dev/src/cmd/compile/abi-internal) and
  [closure escape flow](https://go.dev/src/cmd/compile/internal/escape/escape.go).
- Node runs callbacks on an event loop and uses a worker pool for selected
  expensive operations. Its small-thread model suits the VJBlog request path,
  but blocking work must never run on the event-loop owner.
- Go separates goroutines, OS threads, and execution resources, and integrates
  network readiness with waking parked goroutines. This is the candidate model
  to compare if equivalent CPU-heavy workloads show a need for parallel VJ
  tasks; it is not required to implement task semantics.
- Swift structured concurrency propagates cancellation through child tasks,
  and cancellation remains cooperative. VJ adopts the downward scope signal
  and explicit checks, but does not adopt TaskGroup's lexical join requirement:
  VJ tasks are shared values and may be observed by multiple consumers. VJ-level
  scope completion and host-resource cleanup still need implementation.

Sources: [Rust Future and wake protocol](https://rust-lang.github.io/async-book/02_execution/02_future.html),
[Rust lifetime rules](https://doc.rust-lang.org/book/ch10-03-lifetime-syntax.html),
[Node event loop and worker pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop),
[Go scheduler concepts](https://go.dev/src/runtime/HACKING),
[Go network poller](https://go.dev/src/runtime/netpoll.go),
[Swift cooperative cancellation](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/concurrency/),
[Swift task-group cancellation propagation](https://docs.swift.org/latest/documentation/swift/taskgroup/).

## Invariants and failure handling

## Iterative hot-call activation dispatch

The public task semantics above remain unchanged. The initial dispatcher has a
structural issue: a hot async call made from an executing VJ function enters
`invoke → start_async_task → advance_task → run_frame_until_suspend` before the
caller resumes, and nested async calls repeat that Rust call chain. The
preserved 100,000-request profile confirms this re-entry path in the inclusive
call graph. Its separate process-wide top-of-stack summary reports 363 samples
for `run_frame_until_suspend` and six for `advance_task`, while per-thread stack
summaries use a different aggregation. These raw counts cannot be compared as
exclusive CPU shares. Removing recursive wrapper entry may improve stack
behavior, but current evidence does not make it the primary CPU-cost root. The
paired route benchmark still misses throughput and CPU gates; first obtain
owner-thread CPU attribution for dispatcher work, value clone/drop, allocation,
and hashing, separated from host I/O and scheduler waits.

Replace the per-task recursive entry with one interpreter-owned activation
dispatcher. A dispatcher activation owns the current function, frame, active
task identity (if any), and cancellation scope. Its explicit caller stack owns
parked caller frames and the continuation needed to return either a synchronous
value or a child task handle. The stack is the single owner of in-flight VM
frames; a running task record must not simultaneously own its active frame.

For a synchronous call, the dispatcher pushes the caller activation, creates
the callee frame, and continues in the same loop. On return it validates the
callee result, restores the caller, and fills its SSA destination. For an async
call, it allocates a generational task record in `Running` state, pushes the
caller with an async-call continuation, installs the new task's scope, and
executes the child frame in the same loop. This preserves hot semantics: child
effects occur before the call expression returns, and execution continues until
the child returns, fails, or reaches its first await.

When a nested task returns, the dispatcher type-checks and settles that task,
restores the caller's cancellation scope, and writes the `Task<T>` handle into
the caller's destination. An unhandled child error settles the child as failed;
it does not synchronously throw out of the async call expression. If the caller
later awaits that handle, the existing await-result path observes the stored
failure. When a nested task suspends on a pending dependency, the dispatcher
applies CFG liveness, stores the suspended frame and wait edge in the child task
record, then restores the async caller with the child handle. If the dependency
is already settled, it places that outcome in the child frame and continues the
same dispatcher loop without unwinding into Rust or scheduling a redundant
turn.

The root task entered by the ready queue uses the same activation dispatcher.
On root suspension it parks the frame and returns control to the scheduler; on
root completion it settles normally. Thus the ready queue remains the owner of
resumed roots, while nested hot calls use the existing dispatcher turn. No
worker thread, cold future, extra interpreter, benchmark-only path, or
permanent legacy adapter is introduced.

Ownership and failure rules:

- Each activation owns one frame and one cancellation-scope context. Pushing a
  child transfers the caller frame to the activation stack; popping transfers
  it back. A task record owns its frame only while parked or queued, never while
  that frame is active in the dispatcher.
- The currently active frame and every saved caller frame remain visible to
  the shared GC root visitor. Task records continue to root parked continuations,
  wait edges, and terminal results. Collection during child execution must see
  both child and parked parent frames.
- A child suspension may unwind only to its async-call boundary. A synchronous
  caller belonging to the child must already have returned; crossing an
  unrelated task boundary is `InvalidControlFlow`.
- Activation depth is counted across synchronous and nested async activations.
  Exceeding the configured limit fails deterministically and restores the
  caller stack, active scope, and task state so the interpreter can be reused.
- Every exit path restores the previous active scope. Child failure, result
  type mismatch, cancellation, bad await target, cyclic await, malformed CFG,
  and missing task/frame identity cannot leave a task in `Running` or retain a
  caller frame.
- A task that suspends keeps the existing liveness-filtered frame. Immediate
  fulfillment or rejection continues in the same dispatcher turn; pending work
  registers one waiter and transfers ownership to the task record.

Migration and acceptance:

1. Introduce explicit activation boundary/continuation types and route ordinary
   synchronous calls through the dispatcher without changing task behavior.
2. Move root ready-task advancement onto the same dispatcher and verify task
   state transitions and GC roots.
3. Replace nested async `call_value` recursion with inline async activations;
   delete the recursive async entry once no product path uses it.
4. Cover nested hot side-effect order, nested calls that return before first
   await, pending and already-settled awaits, child rejection then later await,
   cancellation-scope restoration, activation-limit recovery, collection while
   a parent is parked, and repeated/shared awaits.
5. Run the full engine and CLI suites, then repeat the same qualified 16-path
   cold-source VJ/Node benchmark and a separate diagnostic profile. Keep the
   change for its stack/architecture value if correctness passes; claim
   performance progress only if the paired throughput or CPU result improves
   beyond run-to-run uncertainty without regressing another gate. Confirm that
   nested calls no longer recurse through `advance_task`, while measuring the
   dispatcher self-time separately from wrapper removal.

Lua's explicit `CallInfo` activations and iterative continuation unrolling
provide the closest execution-stack precedent; VJ adapts VM-owned activations
without copying Lua's C-recursion boundary. V8's async continuation trampoline
preserves JavaScript's hot Promise semantics while resuming a saved activation;
VJ uses the same separation between language semantics and host call stack, but
does not copy V8's generator representation. Rust's state-specific coroutine
frames inform suspended-frame liveness, but its cold `Future::poll` entry does
not satisfy VJ's hot-call contract. These mechanisms support the design shape;
the benchmark and semantic tests decide whether this transfer benefits VJ.

1. Calling an async function starts it exactly once; resuming it never restarts
   its body from the beginning.
2. Only an async execution context may await. A failed task resumes the waiter
   with a thrown error; an unhandled error settles the waiter task as failed.
3. Each task settles once as fulfilled, failed, or cancelled. Repeated awaits
   observe that same outcome.
4. A task continuation never runs concurrently with itself. Wake notifications
   may race with cancellation or completion, but state transitions are
   serialized and terminal states are immutable.
5. Values live across suspension remain strongly owned and traceable. Host
   resources held across suspension have explicit close/cancel behavior.
6. Scheduler, worker, and backend failures are reported as runtime errors and
   cannot be converted into a successful task result.

## Migration and acceptance

1. Complete: `Task<T>`, async function identities, call/await typing, and
   rejection of awaits outside async functions or on non-task values.
2. Complete for the current CFG subset: typed suspend/resume edges and liveness
   facts lower into an interpreter frame that spills live locals and SSA values.
3. Implemented baseline: hot calls, typed arena-owned generational task handles,
  shared/repeated awaiters, single settlement, chained wakeups, failure
  propagation, host-API cancellation scopes, explicit cancellation pumping
  that detaches suspended waiters, and safepoint reclamation of unreachable
  terminal tasks. Add VJ-level structured scope
  completion, cancellation handlers, caught-failure edges, automatic
  safepoint scheduling, and suspended root lifecycle integration.
4. Integrate real host I/O operations with explicit effects, ownership, failure,
   completion, and cancellation contracts.
5. Extend semantic tests to cancellation, catch propagation, duplicate/late
   wakeups, task lifetime, and long-running host operations.
6. Run identical VJ/Node application requests and lifecycle behavior.
   Performance remains `Unknown` until the ordinary replacement launch path is
   measured against the fixed equivalent workload.

The replacement must not retain the legacy Promise/event-loop implementation
or introduce a permanent compatibility adapter. Legacy behavior is used only
as an observable contract for the selected workload.
