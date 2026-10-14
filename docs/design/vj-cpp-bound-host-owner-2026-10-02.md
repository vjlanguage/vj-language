# Fixed Execution Host Registration

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented; component and five-strategy sampled public-read acceptance passed; full execution boundary incomplete.

## Scope and ownership

The current product supplies separate callbacks to native execution and each
scheduler drive; HttpService also retains host context and callback. Replace
that selection model with one VjCppHostCallFn, used by every product backend.
The scheduler owns a fixed registration borrowed from ProductRuntime. Register
once, before driving user code, with matching value and Task arenas. Reject
rebinding, late registration, null callback and arena mismatch without mutating
previous registration. Host-free programs may drive without a registration.
ProductRuntime outlives the scheduler and owns service references; Task services
and HTTP are destroyed before the scheduler. No process-global state is added.

The scheduler publishes roots and invokes the bound callback. It remains the
single owner of Task admission and settlement. Task-producing operations use the
scheduler already retained by ProductRuntime, just as service owners do. The
host callback validates module, result and argument contract plus the two arena
identities. HTTP drives its scheduler without retaining another host selection.
Compiled code retains the same product callback/context in its existing native
execution context. Native compiler ABI layout is unchanged; the unversioned
scheduler C source API changes and all callers must rebuild.

## Migration

Remove VjCppScheduledHostCallFn and call_scheduled_product_runtime. Add explicit
scheduler host registration; remove per-drive callback/context parameters. Move
Task service submission into call_product_runtime, then remove HTTP's duplicated
host callback fields and constructor parameters. Update all C++ fixtures rather
than retain the old signature through an adapter. Preserve complete checking and
ordinary source command behavior. No Rust or Cargo files may change.

## Invariants and failure modes

Host registration is owner-thread setup; borrowed context must outlive scheduler
execution. Root publication follows existing collection capability rules. Task
handles must belong to the bound scheduler's Task arena. Returning a Task does
not suspend the caller; suspension and checked settlement remain explicit. This
component does not supply native async frames, globals/capture access or complete
AOT. Admission rules must not be expanded before their own owner tests exist.
Allocation and caught failure policies remain those of the current owner.

## Mature implementation comparison

[Swift Task ABI](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/ABI/Task.h)
separates owned job/task state and executor identity from arbitrary drive-time
selection. The applicable principle is explicit lifetime and executor ownership,
not adoption of Swift layouts. [LLVM coroutines](https://llvm.org/docs/Coroutines.html)
separate coroutine entry, suspension and resume/frame storage. One Task-producing
host callback therefore cannot replace a resumable native execution design.

## Acceptance

Test valid registration, null scheduler/callback, wrong arenas, repeated and late
binding, common callback Task creation, settlement and captured handler dispatch.
Run checked-source IR fixtures and HTTP bind/destroy/graceful/slow-drain cases.
Build five flags and repeat ordinary equivalent Node comparisons with recorded
source and product hashes. Publish all losses; no estimated benefit or speedup
claim is made before measurement. Full execution-boundary acceptance remains
separate from this first ownership replacement.

## Implementation checkpoint

The scheduled callback type and product implementation are removed. Scheduler
registration is fixed before the first drive; HttpService no longer stores a
callback or context. ProductRuntime uses its existing owned scheduler for Task
services, and the native context now initializes both arena identities explicitly.
All seven changed C++ sources/headers/tests are frozen for product measurements.

Debug component checks pass for every strategy and its StrategyCallExecutor.
The typed scheduler checks reject null scheduler/callback, each wrong arena,
replacement context and replacement callback, and registration after an initially
host-free drive. Rejected replacement leaves the original external Task producer
active. Settlement, captured handlers, cancellation and both collecting and
non-collecting root probes pass. Seven HTTP lifecycle/dispatch cases pass in Debug
and ASan/UBSan. The ASan/UBSan typed scheduler passes. Selected-product IR Debug
checks pass 44/44, and migrated checked-source frontend tests pass. These are
scoped checks, not complete native async or platform acceptance.

The initial test migration omitted two HTTP binding arguments and a new fixture's
exact result identities; both test-only failures were corrected before the frozen
acceptance revision. Read-only C++ source review approves the final ownership delta.
No performance improvement is inferred from these checks.

## First candidate measurement and borrowed registration experiment

The first candidate rebuilt all five flags, passed module/uncalled-body checks,
and qualified one million ordinary public-read responses. Its paired Node gates
pass, but ten alternating retained typed-slot baseline/candidate pairs (400,000
qualified responses with Node controls) establish a regression: throughput ratio
0.966381 [0.961293, 0.973524], CPU/response 1.032389 [1.024129, 1.040486], and p95
1.033312 [1.028003, 1.035549]. Readiness and end RSS intervals include no change.
This first candidate is not accepted as a performance improvement. Its complete
records are archived under cpp-bound-host-owner-2026-10-02; the regression is not
hidden by its passing Node gates.

ARM64 disassembly shows scheduled_host_call increasing from 464 to 512 bytes
(12 instructions) and its stack frame from 128 to 144 bytes. The common product
callback also changes, so assembly alone does not attribute the full regression.
The next experiment borrows the immutable registered callback/context once per
scheduler turn instead of reloading it through the scheduler on every host call.
The scheduler remains the sole registration owner; no external drive-time
selector or old callback type returns. Borrowed fields do not outlive the turn.
No improvement is claimed until ordinary retained-product comparison completes.


## Borrowed-registration acceptance checkpoint

The borrowed registration candidate passes all five Debug backend components and
StrategyCallExecutor checks, 15 ordinary module fixtures, and five uncalled imported
body rejection cases. ASan/UBSan checks pass for the typed scheduler and all seven
HTTP request/dispatch/lifecycle cases. An initial CTest expression matched no tests;
it is retained as non-acceptance evidence. The corrected invocation uses
`--no-tests=error` and records all seven cases. Read-only C++ review approves both
turn-context constructions and their unchanged lifetime/root/arena contracts.

Ten alternating comparisons against the retained package-selection revision
qualify 400,000 measured responses, including Node controls. Throughput ratio is
1.008441 [0.994954, 1.018834], CPU/response 0.995968 [0.984127, 1.008000], and p95
0.992515 [0.988135, 1.000201]. Readiness is 1.013055 [0.992979, 1.062182] and end RSS
0.996951 [0.994219, 1.001524]. Every interval includes 1. This run does not establish
an incremental speedup or reproduce the first candidate's stable loss. A direct
retained first-candidate comparison is required to isolate the borrowed-field
change; cross-run differences alone do not establish its causal benefit.

Evidence stage: `cpp-host-registration-borrow-2026-10-02`. The current source and
all five rebuilt products are frozen for ordinary Node comparisons. Complete
program/global/capture authentication and native resumable execution remain open.


## Final measured outcome

The separate first-candidate control establishes throughput +4.0904%, CPU/response
-3.1373% and p95 -3.7166%, with intervals excluding no change. Startup and RSS
remain inconclusive. The original package-selection comparison does not establish
incremental improvement. The regression is removed; this is an ownership
replacement with no demonstrated net speedup over the pre-refactor product.
All five fresh ten-pair Node comparisons satisfy central and interval sampled
gates; 1.8 million measured responses qualify across these and both controls.
See [the result report](vj-cpp-host-registration-borrow-result-2026-10-02.md) for
absolute values, intervals, retained negative results and full-goal limitations.
