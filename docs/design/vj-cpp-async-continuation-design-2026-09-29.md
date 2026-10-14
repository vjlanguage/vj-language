# C++ Async Continuation Design

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-29
Status: Candidate C++ design, not a selected final runtime architecture. C++ B
has a retained execution ABI for `Suspend`/`ResumeValue`, a scheduler callback
for async direct calls, child execution sharing per-run globals, and a
single-owner C++ Task scheduler. ABI tests cover nested async calls and external
Task settlement/resumption, in addition to typed arguments, Task roots, child
execution, and global visibility. Product integration is still missing; async
application startup and benchmarks remain unmeasured.

## Confirmed blocker

The C++ B Release binary was invoked through the ordinary product command:

```sh
VJ_CACHE_DIR=/private/tmp/vj-cpp-b-api-cache-20260929 \
  engine/target/release/vj run vjblog/api.vj
```

Compilation reaches the checked CFG, then rejects the reachable entry as
`DeclarationId { module: ModuleId(0), item_index: 28 }` because it is
asynchronous. Counting the root module's items maps this to `async func main()`
in `vjblog/api.vj`. The entry awaits database open/query operations and the HTTP
server task. This is now the earliest confirmed application blocker; request
throughput and C++ B startup performance remain unmeasured. The backend error
now reports declaration, module, async status, and capture count so later
failures do not collapse distinct causes into one message.

## C++-first design candidate

During the C++ strategy stage, C++ owns source Task identity, child execution
owners, runnable/waiting state, dependency edges, cancellation, and continuation
resumption. The five C++ execution strategies should share these runtime
contracts instead of adding backend-specific schedulers. Rust remains outside
this stage; its CLI/host-service bridge is not the owner of C++ source-task
state. This is a candidate to implement and measure, not a decision for a
future Rust fallback.

The C ABI execution owner has `create`, `step`, `resume`, roots, child-create,
and `destroy` operations. A step runs until return or suspension, returning an
awaited Task handle; the execution retains its activation, globals, and caller
frames. A child execution shares the parent's per-run globals and starts at a
checked async function without rerunning module initialization. The scheduler
owns generational Task handles, runnable and waiting states, dependency edges,
external completion, failure propagation, and cancellation. It resumes parked
activations only after validating scalar representation and exact awaited
result-type identity. Host calls publish roots from every scheduled continuation
and fulfilled managed-value result, including parked tasks. ABI tests cover
nested async-await plus a host-created external Task that returns `PENDING`, is
settled, and resumes the root execution. An interleaving test parks one child
with a managed handle, runs another child's host callback, and verifies that
the parked handle remains in the scheduler-wide root set. The ordinary
synchronous C++ B product path does not yet use the scheduler, so application
behavior and performance remain unproven.

The checked CFG descriptor carries the function's async bit into C++. C++ B
uses it to require a Task-valued direct-call result and invoke a scheduler
callback instead of pushing an async callee onto its synchronous activation
stack. A focused ABI test supplies a probe callback and verifies the target,
typed argument, a live Task root, arena identities, and returned Task handle.
The child-execution API starts the checked async function on the same program
and shares the parent's global-state owner. Host calls, async child creation,
and parked execution root queries use the same root enumerator. The ordinary
product runner still rejects reachable async declarations because it does not
yet connect the product host bridge to the C++ scheduler lifecycle.

The target is for a checked async call to create a C++-owned VJ Task whose
continuation points to the retained program owner. Host I/O stays behind the
declared host ABI; a scheduler-aware callback can create an external Task, then
the owner thread settles or rejects it when the operation completes. The C++
product bridge owns host-service adaptation during this stage. Database and
HTTP behavior must not be embedded in the interpreter or scheduler.

## Ownership and invariants

- The compiled C++ program owner outlives every C++ continuation it created.
  Its final release occurs only after all associated Tasks have settled or
  cancellation has destroyed their activations.
- Each suspended activation records function identity, block and predecessor,
  next instruction, initialized typed slots, locals, pending call destination,
  and awaited result destination. Values live across suspension are derived
  from checked CFG liveness; dead SSA values are not retained as roots.
- During the C++ strategy stage, the C++ TaskArena/run loop is the sole
  authority for Runnable, Waiting, Fulfilled, Rejected, and Cancelled source
  Tasks.
- The scheduler resumes an activation only after its dependency settles and
  injects a value whose runtime type matches the CFG's `result_type`.
- Every C++ Task handle carries its TaskArena identity in `VjValue.auxiliary`
  and slot/generation in `payload`; foreign arenas are rejected. Host-operation
  handles require an explicit wrapper/translation boundary before entering
  this arena.
- Suspended C++ activations publish live managed-value and Task roots through
  the common engine-continuation root contract. Host-call roots and suspended
  roots use one owner and one safepoint policy.
- The C++ run loop must receive host completions without blocking source-task
  execution. HTTP callbacks must remain serviceable while request Tasks wait.
- Cancellation, cyclic await detection, host failure, task result mismatch,
  and C++ owner destruction have explicit terminal paths. No panic or C++
  exception may cross the C ABI.

## Mature runtime comparison

Rust's `Future::poll` returns `Pending` without blocking and registers a Waker;
the executor polls again after a wake. This is useful contract evidence for the
C++ candidate: park once, then enqueue on wake instead of polling or blocking.
See the [Rust Future contract](https://doc.rust-lang.org/std/future/trait.Future.html).

Go separates goroutines from worker threads and schedules runnable goroutines
from queues; a goroutine blocked on I/O does not busy-spin. Its M/P/G design is
more parallel and lower-level than the current VJ task model, so VJ should
borrow the distinction between runnable and waiting work rather than copy Go's
thread scheduler. See the [Go runtime scheduler](https://go.dev/src/runtime/proc.go).

Node.js keeps JavaScript callbacks on an event loop and delegates selected
blocking work to its worker pool. VJ's server must likewise keep request
callbacks serviceable while application Tasks wait; synchronously blocking C++
on `db.open`, `db.query`, or `http.serve` would break the equivalence workload.
See [Node's event-loop guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop).

## Implementation sequence and gates

1. C++ B now implements the TaskArena and single-owner scheduler contract:
   generational handles, runnable/waiting tasks, dependency edges, external
   settlement, failure propagation, and cancellation. ABI tests prove nested
   awaits, external completion/resumption, rejection, cancellation, and
   invalid-result rejection, exact type-identity mismatch, cyclic wait, and
   scheduler-wide parked-task roots. Forced-collection validation remains.
2. Implement the product host bridge, source graph, and checked-program lowering
   in C++. No Rust source, build glue, CLI translation, or FFI adapter is part
   of the C++ strategy stage.
3. Once the C++ A-E implementations and standalone semantic gates are complete,
   integrate the C++ frontend and selected runtime with ordinary `vj run`, then
   validate `vjblog/api.vj` against the fixed populated fixture and all route
   contracts. Keep each strategy independently selectable at build time.
4. Only after those semantic gates pass, benchmark cold-source startup and
   sustained route traffic against the matched Node implementation. Until
   then, all C++ application and performance scores remain Unknown.

## Evidence boundary

The existing Rust implementation is read-only behavioral evidence during the
C++ strategy stage. Its async implementation is not the C++ scheduler owner,
and no Rust execution strategy or integration bridge is being implemented in
parallel. The C++ scheduler is validated in focused standalone ABI tests. The
ordinary application path, semantic parity, and performance comparison remain
unimplemented and unmeasured.

## Validation record

On 2026-09-29, `cpp-typed-slot-interpreter` built and passed CTest with the
standalone nested async, external Task settlement, rejection, cancellation,
wrong-result-tag, type-identity mismatch, self-cycle rejection, and cross-task
root-visibility cases. The same test passed under AddressSanitizer and
UndefinedBehaviorSanitizer. The `cpp-tiered-jit`
selection also configured, built, and passed CTest using Homebrew LLVM 22.1.8
from `/opt/homebrew/opt/llvm`; the first configuration attempt omitted
`LLVM_DIR`, then succeeded when pointed at the installed CMake package. Its
existing `native_baseline.cpp` switch emitted one warning for unsupported
opcodes. The Rust CLI bridge compatibility selection passed 12 filtered tests,
and the C++ scheduler header passed a C compiler syntax/layout check. No Rust
source file was edited in this work. These are compile and semantic checks, not
product-path async or performance evidence.
