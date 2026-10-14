# VJ Runtime Architecture Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Frontend/session and static-check boundaries are selected and partially implemented. Typed CFG, liveness-spilled async frames, task settlement, a single-owner ready queue, synchronous stdout, and dynamic JSON host services are implemented for a checked subset. Full host/runtime coverage and integration with the repository's current `vj run` launcher remain incomplete; value ABI and collector remain workload-gated.
Scope: The architectural boundary from a fully checked program to ordinary `vj run` execution.

## Decision summary

The replacement compiler will lower a fully checked program into a typed,
control-flow-oriented intermediate representation (IR). The IR is the sole
semantic input to execution backends. Backends must not resolve names, infer
types, or reconstruct control flow from source text. Async functions use the
same control-flow IR and gain explicit suspend/resume edges plus a frame layout
derived from liveness. This is a compiler contract, not a commitment to a
particular VM, JIT, native compiler, scheduler, or memory manager.

The replacement host and build use Rust/Cargo. Static imports form a canonical
module graph; the full reachable graph, including uncalled function bodies, is
checked before user code executes. Runtime module initialization follows a
deterministic dependency-first plan and executes each source module once.
Language-level async calls are hot and return shared `Task<T>` values; awaiting
a task observes its single terminal result or failure. Cancellation is
cooperative.

The replacement has an initial async-capable interpreter for checked task
functions. The Rust `vj` binary accepts synchronous or asynchronous entry
functions, and its driver can pump typed host-task completions when the host
provides an event source. The process host provides synchronous stdout, JSON,
an initial HTTP/1 service, and an initial SQLite service through one shared
lazy Tokio owner. HTTP lifecycle/parity and database lifecycle/VJBlog parity
remain incomplete. Filesystem path and metadata operations plus environment
access are implemented; async file contents, cryptography, and Markdown
services remain absent. The Rust target is not yet wired to the repository's
current launcher.
The `driver::run_entry` library API composes package loading, whole-graph
checking, CFG lowering, module initialization, and `main` invocation in one
source-execution path. It supports only the implemented checked language and
host subset. Startup, throughput,
latency, CPU, and memory remain `Unknown`. This document does not turn
candidate implementation mechanisms into measured conclusions.

## Compilation and execution pipeline

```text
source files
  -> package-resolved canonical module graph
  -> syntax trees with source ownership
  -> declaration, name, and type identities
  -> fully checked typed HIR
  -> typed control-flow IR
  -> target lowering and artifact validation
  -> ordinary `vj run app.vj` execution
```

Each boundary has one owner:

| Boundary | Owned facts | Required invariant |
| --- | --- | --- |
| Package graph | Canonical package/module identity, imports, source buffers | Each reachable source module is loaded once; resolution errors retain the importing location |
| Syntax | Source-spanned declarations, statements, and expressions | Syntax nodes do not contain inferred types or mutable runtime state |
| Semantic checking | Declaration IDs, local binding IDs, canonical Type IDs, validated control flow | No executable program is published after any reachable static error |
| Typed HIR | Structured executable bodies, module initializers, resolved identities, canonical types, source locations | CFG lowering performs no source-name lookup or type inference |
| Typed control-flow IR | Explicit operations, control-flow edges, resolved identities, types, source locations, async suspension points | Backend performs no source-name lookup or type inference |
| Runtime | Module initialization, values, tasks, host resources, execution | Each task continuation has one serialized owner; failures cannot become success |
| Launcher/artifact | Ordinary source and validated artifact selection | Artifact loading is versioned and validated; cold-source and warm-artifact costs are reported separately |

`ModuleId`, `DeclarationId`, `LocalBindingId`, and `TypeId` are compilation-
session identities, not persistent artifact identities. A future artifact
format must define its own stable identity and compatibility rules.

## Initial execution backend

The first backend directly interprets typed CFG. This avoids adding a second
instruction format before a representative workload shows that CFG dispatch or
its memory layout is a bottleneck. It is the sole replacement execution owner
while being completed; it is not a benchmark-only path. The backend executes checked synchronous code and the initial async task
subset: hot calls, typed task handles, suspension at `await`, liveness-based
frame spilling, settlement, and ready-queue wakeups. Cancellation, caught task
failures, async host-operation integration, and the full host runtime remain
incomplete.

The host boundary can create typed pending tasks and settle tasks completed
during a host call. Typed CFG carries the selected host ABI declarations, and
interpreter construction calls the host runtime's link hook before any module
initializer can run; the default host rejects programs requiring host modules.
The Rust process host currently implements synchronous stdout plus dynamic
JSON parse, stringify, and validation through versioned `intrinsic.io` and
`intrinsic.json` modules. It uses direct deserialization into ordered VJ
aggregates and validates host ABIs before initialization. One lazy process-wide
Tokio host-service runtime supervises HTTP/1 listener and SQLite operations
through a bounded command set and shared event bridge; these services do not
create independent Tokio owners. HTTP failure lifecycle and protocol parity
remain incomplete. Database support covers async pool open, scalar parameter
binding, detached integer/real/text/null query values, affected-row counts,
transaction-scoped operations on a pinned pool connection, consuming
commit/rollback, rollback during database close, and pool close. Blob values,
typed error outcomes, cancellation propagation, and VJBlog integration remain
incomplete. Filesystem path and metadata operations plus environment access
are implemented; async file contents remain incomplete. `std.url` now parses
ordered query pairs through the Rust form-urlencoded parser; path-segment
decoding remains a router responsibility. HTTP ownership and lifecycle are recorded in the
[HTTP runtime boundary](vj-http-runtime-boundary-2026-09-28.md); JSON semantics
are described in the [JSON host boundary](vj-json-host-boundary-2026-09-28.md).
The current host value representation is a safe Rust enum. Strings and
aggregate values use shared `Arc` storage; arrays use `Arc<Vec<RuntimeValue>>`
with copy-on-write append. The checked language subset requires a mutable
local binding, checks the element type, and lowers append to a dedicated CFG
operation. Captured mutable locals update their managed cell. Read-only array
length is statically typed, while dynamic objects preserve property order and
nominal struct values keep declaration identity and named fields. Array index
assignment, removal, a complete `std.array` module, and broader struct
mutation/method dispatch remain unsupported. This is correctness progress, not
a selected final performance ABI. See the [array and string value
contract](vj-array-and-string-value-contract-2026-09-28.md) and the [struct
value contract](vj-struct-value-semantics-decision-2026-09-28.md).

The source driver composes the selected frontend and executor boundaries but
does not own alternate parsing, checking, or execution logic. It loads the
package resolver from the entry source and explicit standard-library/host
inputs, checks the complete reachable graph, finds the entry module's `main`
declaration, lowers once to typed CFG, then lets the interpreter initialize
modules and invoke `main`. Failure at any earlier phase prevents user code from
running. Library `run_entry` accepts only a synchronous zero-argument `main`;
the executable-entry boundary also accepts async `main` with an `int` or `void`
result. The executable driver waits for typed host-task completion events on
the interpreter owner and fails explicitly when a pending task has no event
source, carries a root cancellation scope into host tasks, and observes
cooperative cancellation while waiting. `ProcessHost` now provides events for
the initial HTTP/1 service, but not a complete transport lifecycle or other
production I/O services. Argument conversion belongs to the CLI
boundary. The Rust `vj` binary target invokes this API, renders source and
semantic failures, and connects `std.io` to a versioned stdout host ABI. It
has not replaced the repository's current launcher. Its default
standard-library location is the source tree used at build time;
installed-toolchain discovery, complete diagnostic rendering, production
host events, argument conversion, and the production host catalog remain open.
Host link adapters
must validate stable module names, ABI versions, and function signatures; the
driver does not infer compatibility from a module name alone.

`Int` is a signed 64-bit two's-complement value. Addition, subtraction,
multiplication, and negation wrap; division and remainder by zero are runtime
errors; `Int::MIN / -1` and `Int::MIN % -1` produce `Int::MIN` and zero
respectively. This adopts Go's deterministic fixed-width overflow principle
without adopting Go's complete numeric semantics. Integer literals must fit
`Int`, except the directly negated magnitude used for `Int::MIN`. Float
literal values must be finite `Float64` values; runtime floating-point
operations use IEEE-754 behavior. These range errors are found by full static
checking before module initialization or host effects. See the [Go language
specification](https://go.dev/ref/spec#Integer_overflow).

Go SSA informs the explicit single-definition value and block model. LLVM's
reference rules that phi operands belong to predecessor edges inform CFG
liveness and interpreter phi selection. The execution layer adds no source
name lookup: host functions receive resolved identities and user functions
are selected by `DeclarationId`. Module initialization tracks unstarted,
running, initialized, and failed states so failure cannot replay earlier
user-visible effects if entry is retried.

Sources: [Go SSA backend](https://go.dev/src/cmd/compile/internal/ssa/README),
[LLVM phi semantics](https://llvm.org/docs/LangRef.html#phi-instruction).

## Initial async executor topology

The first async executor uses one scheduler owner and a ready queue; host
I/O can create typed pending task handles and settle them on the owner thread. This
matches Node's event-loop ownership model and the current I/O-heavy VJBlog
target, keeps task transitions serialized without locks, and makes duplicate
wakeups straightforward to reject. Blocking host work must run outside the
scheduler owner. The runtime boundary will permit a later worker pool, but VJ
will add one only if full-equivalence CPU-heavy workload profiles show that
single-owner scheduling is the limiting cost. This is an implementation
starting point, not a performance claim; the application benchmarks decide
whether it remains suitable.

## Typed control-flow IR

The source AST is useful for diagnostics and source-oriented tools, but is not a
runtime contract. A typed high-level representation first copies accepted
function bodies and module initialization into nodes whose references carry
resolved identities and whose expressions carry canonical types. This keeps
source parsing and semantic facts out of later code generation. The typed HIR
then lowers to a control-flow IR that represents operations and terminators
explicitly, including local reads/writes, calls, branches, returns, throws,
module-value access, and host calls. Every local operand refers to a resolved
binding ID; every value-producing operation carries its canonical type ID and
source span. Module initialization follows the checked dependency order.

The Rust implementation produces typed HIR for checked named functions,
module constants, runtime module values, and top-level statements. A typed CFG
lowerer now emits explicit blocks and terminators, typed SSA temporaries,
resolved local/global accesses, calls, aggregate construction, branches,
short-circuit control flow, conditional-expression phis, and suspend/resume
edges. Module initialization is represented in dependency order. The CFG
retains a borrow of its session-owned type table so its `TypeId`s cannot outlive
their owner. The synchronous CFG interpreter is implemented for the currently checked
subset plus initial async task execution. Its owned frames pause at CFG
suspensions, spill only values identified as live by CFG liveness, and resume
with the settled task result. Task handles and a single-owner ready queue are
implemented inside the interpreter. Task handles include an interpreter arena
identity as well as a slot and generation, preventing cross-interpreter aliasing.
Cancellation, caught failure propagation, the complete host runtime, automatic
safepoint scheduling, and integration with the repository's current launcher
remain incomplete.

Array `for-in` is implemented end to end for statically typed `Array<T>`.
The iterable expression is evaluated once; CFG carries explicit body/exit
edges, and the activation owns the iteration index while the array remains a
typed SSA value. CFG liveness therefore preserves the array across an `await`
inside the loop. `break` and natural exhaustion clear the loop state at its
exit, so re-entering the same loop statement in an outer loop starts at index
zero. The checker rejects non-array iterables and loop bindings are immutable.
The initial array-only boundary is documented in the [array iteration
contract](vj-array-iteration-contract-2026-09-28.md); a general iterator
protocol remains open.

First-class function values are also a required VJBlog feature. The selected
closure contract uses resolved lexical binding identities and lets captured
mutable bindings outlive their creating frame. Name resolution now publishes
precise capture sets keyed by closure span and `LocalBindingId`, including
nested forwarding and unused-binding elimination. The replacement checker and
typed HIR still reject function literals, so captures do not yet reach CFG or
execution. Synchronous VM-to-VM calls now use an
interpreter-owned caller activation vector instead of Rust recursion; the
current executing frame remains a direct dispatcher parameter. A shared root
visitor now enumerates the current frame, parked callers, globals, reachable
task records, scheduler roots, and externally retained task handles. Task
reclamation uses this visitor. The initial single-owner mark/sweep heap traces
managed closures and cells. Threshold checks run at closure-allocation
safepoints, where the current frame is included in the root set; collector
policy and collection cost remain unmeasured on an equivalent application.
The callable, capture, and heap ownership boundary is recorded in the [closure
and managed heap decision](vj-closure-and-managed-heap-decision-2026-09-28.md).
Collector policy, scheduling, and root-liveness policy remain open pending
equivalent application profiles; this document does not select a performance
strategy.

The first IR must preserve source evaluation order and observable failure
points. It must model short-circuit conditions, definite initialization,
function completion, thrown errors, and resource cleanup before optimization
may reorder or remove operations. Optimization passes consume and preserve
explicit IR invariants; they do not add hidden runtime behavior.

This contract draws on Rust MIR's simplified control-flow representation for
flow-sensitive analysis and code generation, and on Go SSA's explicit value
flow and compiler passes. VJ does not inherit Rust's borrow checker or Go's
source semantics. Its IR must support VJ's selected `Task<T>` and managed-value
semantics.

Sources: [Rust MIR overview](https://rustc-dev-guide.rust-lang.org/mir/index.html),
[Rust MIR construction](https://rustc-dev-guide.rust-lang.org/mir/construction.html),
[Go compiler SSA](https://go.dev/src/cmd/compile/internal/ssa/README).

## Async lowering and task ownership

An async function call starts the body immediately and returns a hot,
shared `Task<T>`. Before its first pending await, execution proceeds normally.
Each await evaluates its task operand once. A pending task stores a continuation
state and resumes that state exactly once when signalled; awaiting an
already-settled task continues immediately.
Failure resumes at the await as a thrown VJ error. Unhandled failure settles
the current task as failed. Cancellation is observed cooperatively at await
and loop-backedge boundaries.

The typed IR represents suspension as an explicit terminator with a resume
target, checked task/result type identities, and a continuation-owned frame.
Backward control-flow liveness determines which lexical bindings need storage
after each suspension. Expression temporaries and the awaited task handle are
separate frame roots. Frame references remain strongly reachable while parked.
The interpreter task record owns its continuation and terminal result; the
ready queue holds stable generational task IDs, never pointers into expired
stack frames. At an explicit safepoint, the interpreter traces task roots from
globals, nested aggregates, active frames, outcomes, wait relationships, the
ready queue, and the runtime-owned external-root registry; unreachable terminal
records are reclaimed and their slots can be reused without making stale IDs
valid.
The embedder must schedule safepoints and register externally retained task
handles through balanced `retain_task`/`release_task` calls. The interpreter
owns the counted external-root registry. The source driver rejects task values
that would otherwise escape after its interpreter is destroyed.
The host API now provides parent/child cancellation scopes, inherited by VJ
tasks and host tasks, with checks at CFG block boundaries and task settlement.
`Interpreter::process_cancellations` is an explicit owner-thread pump that
detaches waiting tasks from dependencies and schedules them to observe
cancellation. A never-settling dependency therefore cannot keep a cancelled
waiter suspended forever. Settled tasks release continuation frames
immediately. Production host-loop notification/pump integration, VJ-level
scope syntax/joining, cancellation handlers, and integration with the final
memory manager remain open. Duplicate wakeups, cancellation races, and
terminal-task wakeups are serialized by the task state machine.

Rust's coroutine transform supplies the concrete mechanism of assigning
suspension states and saving locals live across suspension. Rust's Future
`poll`/wake protocol is useful for the suspension/wakeup boundary, but its
normally cold, single-consumer future semantics do not match VJ's hot shared
task contract. VJ adopts the state and liveness mechanism, not those value
semantics. Swift's cooperative cancellation and task-group propagation inform
the host scope API; VJ-level scope completion and resource ownership still
require explicit language/runtime integration.

Sources: [Rust coroutine transform](https://doc.rust-lang.org/stable/nightly-rustc/rustc_mir_transform/coroutine/index.html),
[Rust Future/wake protocol](https://rust-lang.github.io/async-book/02_execution/02_future.html),
[Swift concurrency cancellation](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/concurrency/),
[Swift task-group cancellation propagation](https://docs.swift.org/latest/documentation/swift/taskgroup/).

The Rust replacement computes local-binding and SSA-value liveness over the
typed CFG, including phi operands on predecessor edges and loop backedges. It
produces typed spill candidates per suspension and excludes dead locals. This
is a lowering input only; it does not yet emit executable task states or
provide task execution.

## Scheduler, backend, values, and memory

These choices must be made from full-equivalence VJ/Node workloads rather than
language popularity or isolated microbenchmarks:

| Choice | Candidate mechanisms | Decision gate |
| --- | --- | --- |
| Execution backend | Compact bytecode interpreter; fast baseline compiler; optimizing compiler; staged combinations | Run the same checked application cold from source and warm from validated artifact. Compare compile cost, first result, steady throughput, CPU/request, code size, and memory. Node's Ignition/Sparkplug/Maglev tiers show staged execution is viable, but each tier adds implementation and memory cost. |
| Scheduler | Initial replacement uses a single-owner ready queue; later options include readiness polling with a bounded worker pool or Go-style M:N scheduling | Keep one owner for the I/O-heavy baseline. Add pollers and workers only after production host adapters exist and equal-concurrency CPU-bound/I/O-bound profiles show a limit. Node's event loop is efficient for short callbacks but blocking work stalls the loop; Go's scheduler/netpoll adds parallel execution and parked-I/O wakeups with more scheduler state and runtime overhead. |
| Value ABI | Tagged values, NaN boxing, descriptor-based static values, or a measured hybrid | Measure representative scalar, object, JSON, database, closure, and host-boundary traffic, including allocation, tracing, and code-size costs. Keep type identity and runtime representation separate. |
| Memory manager | Precise tracing collector, reference counting with cycle strategy, or region/ownership mechanisms | Specify cycles, FFI roots, async frames, finalization, and pause targets, then measure allocation-heavy and long-lived server workloads. Lua's incremental/generational collector demonstrates tunable pause/throughput tradeoffs; Go's collector demonstrates a concurrent tracing design at a larger-runtime cost. |

Node's ordinary product path is the parity reference, not an architectural
specification. V8's tiered pipeline demonstrates that a fast-start baseline
can coexist with later optimization; it does not prove that VJ needs all V8
tiers. Go's M:N scheduler is a candidate for CPU parallelism and network
readiness; it is not selected before the equivalent workload justifies its
cost. Lua's GC modes demonstrate that collector policy has workload-dependent
tradeoffs, so a generational collector is not selected by analogy alone.

Sources: [V8 Ignition](https://v8.dev/blog/ignition-interpreter),
[V8 Sparkplug](https://v8.dev/blog/sparkplug), [V8 Maglev](https://v8.dev/blog/maglev),
[Go runtime scheduler](https://go.dev/src/runtime/HACKING),
[Go network poller](https://go.dev/src/runtime/netpoll.go),
[Lua 5.4 garbage collection](https://www.lua.org/manual/5.4/manual.html#2.5).

## Migration and acceptance order

1. Complete syntax and whole-graph semantic checking under the existing
   replacement session. Keep unsupported forms as diagnostics until their
   semantics have an explicit checked-IR representation.
2. Lower checked source to typed HIR, then to typed control-flow IR with
   binding/type/source identity and executable operations. Validate each
   lowered operation against checked source behavior and control-flow facts.
   Typed CFG and CFG dataflow now own async liveness; the temporary source-AST
   liveness owner has been removed after branch, loop-backedge, dead-local,
   and temporary-value coverage passed.
3. Typed suspend/resume CFG, live-slot frame spilling, hot task creation,
   settlement, shared awaiters, serialized wakeup, failure propagation,
   host-API cancellation scopes, and explicit safepoint reclamation of
   unreachable terminal tasks now execute in the interpreter. Complete
   VJ-level scope syntax/joining and cancellation handlers, then add catch
   edges, automatic safepoint scheduling, and suspended-root lifecycle behavior
   to this same owner; do not add a second async interpreter.
4. Implement production host async operations with explicit effects, ownership,
   failure, and cancellation behavior. Then add the package, standard-library,
   HTTP, JSON, database, and lifecycle operations required by the fixed
   representative application portfolio.
5. Implemented in the Rust `vj` binary target for synchronous zero-argument
   entry points and `std.io`: `vj run` invokes the source driver and links its
   host ABI before initialization. Wire this target into the product launcher;
   complete installed-toolchain discovery, argument and async-entry behavior,
   and the standard-library/runtime host catalog. Then add validated artifact
   selection without retaining the legacy compiler as a permanent alternate
   path, and verify real checked applications end to end.
6. Run at least ten interleaved VJ/Node pairs for each cold-source and
   validated-artifact path. Publish absolute results, paired ratios, range,
   IQR, confidence intervals, correctness outcomes, and raw data for every
   startup and runtime metric. Only after the replacement owner passes the
   gates may the corresponding legacy production path be deleted.

No step is complete because a design document or an isolated component test
exists. The main acceptance scoreboard remains authoritative for evidence and
performance status; every replacement performance metric remains `Unknown`
until a qualified ordinary-path application comparison exists.
