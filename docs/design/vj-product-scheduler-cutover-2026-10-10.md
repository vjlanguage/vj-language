# Product Scheduler Cutover Contract

## Status

This is an implementation contract for replacing the legacy product execution
owner. It is not a performance result and it does not authorize benchmark
acquisition before the product cutover is complete.

The product C ABI now enters through the replacement `ComponentProductSession`,
which owns `ComponentJobRuntime`, `ComponentJobScheduler`, and the typed HTTP
coordinator. The five existing C++ policies (Native, Typed, Tiered, Trace, and
AOT) are still legacy strategy implementations; their product-level admission
through this owner has not been proven. This source cutover is not a
performance result.

## Verified product gates (2026-10-11)

The maintained product path now has executable evidence for the following
replacement-owner boundaries:

- The asynchronous HTTP fixture passes through both a source run and a checked
  `.vjp` artifact run. It verifies success, an exact JSON `500` rejection body,
  listener continuity after a rejected handler, abort handling, and shutdown.
- A rejected handler Task is handled as a request-local failure. The coordinator
  responds only to the matching transport identity, releases the scheduler slot
  without advancing its stale id, and leaves peer requests and the listener
  alive.
- Component database fixtures pass through ordinary `vj run`, including SQLite
  open, execute, transactions, rollback, commit, optional failure paths, and
  repeated query cleanup.
- The real VJBlog JWT/CRUD/CORS matrix and clean-machine onboarding pass through
  the component runtime.
- The former staged clean-launcher check was retired on 2026-10-11 after it
  was found to depend on the deleted `stdlib/express` package and the retired
  compiler-service/backend identity. The maintained clean-machine onboarding
  check is the current package-startup gate.

These are correctness and ownership gates only. They do not establish Node.js
relative startup, throughput, latency, CPU, or memory parity.

The ordinary Zig CLI now compiles the replacement product source set directly.
It no longer adds `program_instance.cpp`, `typed_slot_interpreter.cpp`,
`strategy_call_executor.cpp`, `native_root_dispatch.cpp`, or any of the five
strategy backends to the product executable. The CMake
entry point is retired and rejects the historical strategy matrix. The direct
code owner used by the guarded Zig build remains a separate CMake subproject;
it does not expose a product execution selector.

## Replacement owner

The replacement product session owns exactly one authenticated program domain:

```text
CheckedComponentProgram
  ├── ComponentReferenceOwner
  ├── ComponentModuleState
  ├── ComponentEnvironmentStore
  ├── ComponentTaskStore
  ├── ComponentHeap
  ├── ComponentJobOperations
  ├── ComponentJobScheduler
  └── HttpProductCoordinator
```

The CLI and public C ABI see only an opaque product session. They must not
construct `ComponentExecutionSession`, `ComponentActivation`, or legacy
callback events directly.

## Ownership invariants

1. A request, timer, or source service entry is admitted as a scheduler root.
   Its Task, job frames, continuation, and failure state remain owned by the
   scheduler slot until terminal settlement.
2. Module state is a persistent typed storage owner. It is not represented by
   a registered activation frame and is not replayed when another request is
   admitted.
3. Host operations are serialized through one product operation owner. HTTP,
   database, filesystem, and string/aggregate operations share the same
   checked program, heap, reference, module, environment, and root domains.
4. The HTTP coordinator owns transport identity and maps it to scheduler Task
   identity. It never retains a `ComponentExecutionSession::EventId`.
5. Collection freezes the scheduler, module state, environment state, task
   store, and heap through one product checkpoint. No legacy activation root is
   added as a compatibility root.
6. Shutdown first stops admission, then drains or cancels scheduler slots and
   native producers, then retires transport and compiler owners. Destruction
   order is part of the product contract.

## Required replacement seams

### 1. Module state

`ComponentJobScheduler::submit_root` must bind an authenticated
`ComponentModuleState` before the root becomes Ready. A root that can execute
global instructions without this owner is invalid.

### 2. Host operations

`ComponentJobOperations` must expose the complete admitted host operation set,
including database and HTTP completion boundaries. The scheduler must return a
typed boundary to the coordinator instead of calling legacy activation hosts.

The first implementation seam is `ComponentJobScheduler::complete_effect`.
It completes the exact pending instruction through the running slot's typed
value access and settles a failed producer through the scheduler. This is a
boundary API, not a product cutover: the HTTP and database coordinator still
has to be implemented and the legacy activation host must not be called from
that callback.

The scheduler now also owns the remaining built-in completion boundaries:
`complete_global`, `complete_closure`, `complete_shared_local`, and
`complete_allocating_kernel`. Each authenticates the scheduler slot before
touching a job and settles an execution or allocation failure through the same
producer path. This removes a class of coordinator implementations that would
otherwise reach through a private active frame and recreate legacy lifecycle
logic. These APIs are covered by compilation and existing scheduler/host
correctness lanes; they do not establish product cutover or performance parity.

The replacement runtime domain is now represented by `ComponentJobRuntime`.
It constructs one checked program domain containing the heap, Task store,
typed module state, environment store, job operations, aggregate executor,
host backend, and scheduler. `ComponentJobPump` drives ready scheduler slots
and dispatches all non-HTTP effects through those owners. Its only
product-specific callback is the HTTP effect.
On a qualified AArch64 build, the runtime also admits one
`ComponentBaselineCode` catalog and passes it to every synchronous, source,
and handler root. Unsupported architectures remain on the same checked job
contract until their native policy has a separately qualified implementation;
they do not select the legacy strategy executor.

The scheduler treats a native callable selected by an indirect call as an
admitted host effect. It does not interpret the encoded host identity as a
language function index. Failed synchronous roots propagate their terminal
failure from `ComponentJobScheduler::Step`; the product pump does not mistake a
failed, queue-empty step for a completed time slice.

`ComponentHttpJobCoordinator` implements the HTTP seam against that runtime. A
loopback correctness case drives a source entry through the HTTP serve effect,
admits a real request as a scheduler callable root, publishes a typed response
Task, serializes the response, and closes the loop. The product session now
uses the same owner and the C ABI no longer constructs the legacy execution
session or HTTP service.
The coordinator also drains native host completions before each scheduler turn,
retains loop work while a listener or producer is live, and settles the source
service Task during graceful drain. This prevents a completed HTTP response
from allowing the loop to exit while the source still awaits a filesystem or
database Task.
The product-session correctness lane now exercises the full C++ product owner:
it starts a fixed-port HTTP entry, sends a real request, requests standalone
signal shutdown, verifies the response, and checks the settled source result.

### 3. HTTP coordinator

`HttpProductCoordinator` submits handler callables as roots, stores only the
transport id and scheduler id, pumps ready/waiting slots, and serializes the
typed response after Task settlement. It must support cancellation and native
completion without creating callback invocations.

### 4. Product entry

`ComponentProductSession` is the replacement product owner. It runs ordinary
synchronous roots through the scheduler's synchronous submission path and runs
HTTP entries through the coordinator. Its typed result retains the replacement
runtime root domain, so the C ABI does not reintroduce a legacy activation.
The old session and HTTP service remain only in historical or component tests
until their test-only ownership is separately retired.

## Five backend policies

The retired standalone CMake entry no longer defines a strategy-call target,
compiler-provider selector, or legacy runtime target. The canonical guarded
Zig product source set also excludes the five policy backends, the typed-slot
interpreter, the program-instance owner, and native-root dispatch. Historical
source files and evidence records remain available for archaeology, but they
are not reachable from a supported product build.

This is a build-boundary retirement, not a claim that the five policies were
reimplemented behind the replacement owner.

The replacement product has one canonical checked execution owner. There is no
remaining five-policy cutover gate: those selectors are retired and cannot be
reintroduced as compatibility backends. Acceptance applies to the canonical
owner's language, host-effect, lifecycle, and representative-product
contracts.

## Cutover gates before performance work

Performance acquisition is forbidden until all of the following are true for
Express and Blog:

- source service entry runs through the replacement scheduler;
- one ordinary request completes with an independent status/body/header oracle;
- database and HTTP asynchronous completions settle through scheduler Tasks;
- cancellation, allocation failure, signal shutdown, and native producer drain
  pass without legacy event or activation owners;
- the canonical component source and checked-program paths pass the same
  product correctness matrix;
- source and effective artifact paths use the same replacement product owner;
- repository search shows no product construction of the legacy execution
  session or callback event types.

Only after these gates pass may the fixed equivalent Node comparison resume.
