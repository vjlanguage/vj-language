# Complete C++ Program Execution: Coverage and Ownership Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: measured coverage audit and selected ownership direction;
compiled resumable execution and portable program artifacts are not implemented.

The [fixed execution host registration](vj-cpp-bound-host-owner-2026-10-02.md)
subsequently replaces the split product callbacks and drive-time host selection.
Its component checks and five-strategy sampled public-read measurements pass;
the first-candidate regression and its controlled correction are retained in the
[measured report](vj-cpp-host-registration-borrow-result-2026-10-02.md). Program/global/capture authentication and native resumable entries remain
unimplemented. The callback names and counts below describe the retained audit
revision, not current source; they are not CPU-share measurements.

## Historical coverage audit before fixed host registration

At this audit revision the accepted five-strategy public-read comparison was the
[target-policy result](vj-cpp-aot-codegen-policy-five-result-2026-10-02.md).
Passing those sampled gates does not establish complete application AOT.
The current AOT strategy compiles called synchronous closures into relocatable
objects and uses the checked-CFG execution owner for unsupported work.

A Debug build from the same frozen 7,274 source inputs ran the ordinary source
application, visited all 19 warmup routes and qualified 30 measured responses.
Its admission diagnostic reports 455 executable checked functions:

| First admission result | Functions |
| --- | ---: |
| Eligible synchronous closure | 257 |
| Non-scalar result under strategy admission | 85 |
| Async function | 60 |
| Global load, opcode 16 | 17 |
| Global store, opcode 17 | 14 |
| Closure creation, opcode 20 | 21 |
| Indirect call, opcode 19 | 1 |

These are first rejection reasons for each transitive closure, not independent
feature incidence or CPU percentages. Of 340 observed fallback dispatch events,
`safeRequestId` accounts for 100, `requestMetadata` for 50, `queryDatabase` and
`query` for 74 each. Remaining events include route construction, startup and
shutdown. Native-to-native calls bypass this dispatch trace. Debug tracing forces
otherwise unsupported dispatch for observation and is not a performance score.

A separate five-second system stack sample used the retained current ReleaseFast
AOT product on the ordinary 120,000-request workload. All responses qualified and
the process exited normally. The censored exclusive flat table contains 527 named
checked-CFG executor samples, 448 SQLite samples and 134 value tracing/sweep
samples. Waiting threads dominate the full table. Stack residence is not CPU
time; these counts identify investigation candidates, not the fraction of the
Node performance gap. Native object symbols may be incompletely attributed.

## Architectural gap at the recorded audit revision

`StrategyCallExecutor` accepts only a synchronous subset and deliberately excludes
Task storage from its admissible scalar values. The native compiler already has
Task tags and arena checks, but that does not make Task-producing product calls
safe: `call_product_runtime` explicitly rejects database operations, while
`call_scheduled_product_runtime` owns database/filesystem/HTTP Task submission.
Compiled entries and checked execution therefore have different host boundaries.
`StrategyCallExecutor::dispatch` also discards its `program_instance` argument,
so compiled code has no authenticated execution-global or capture owner.

The missing mechanism is a common program/execution owner with resumable native
entries. Changing admission predicates alone cannot supply global access, closure
ownership, Task launch, suspension, error propagation or collection roots. No
performance improvement is claimed from these observations.

## Selected ownership direction

One immutable checked program owns function identities, signatures, result types,
constant descriptors, layouts, dependency-ordered initialization and code entries.
One mutable execution owner owns initialized globals, closure/capture storage,
value and Task arenas, activation frames and host service registration. The
scheduler owns ready admission, waiting dependencies and settlement. Generated
code cannot privately duplicate any of these owners or choose a separate host
implementation.

Every backend enters the same authenticated program/execution boundary. Host
dispatch validates checked identity, result identity, argument tags and the two
arenas, then performs either synchronous work or returns an owned Task. Task
production is distinct from suspending the caller. Synchronous calls, closures
and globals use the same canonical identities regardless of backend. Function
values carry the execution owner and capture identity rather than guessed names
or unit-local indices.

Resumable entries operate on scheduler-owned activation state. The entry receives
a checked function identity and start/resume state, and returns completion,
failure or suspension with an owned dependency Task and checked result identity.
Live values are published before suspension using the checked CFG liveness owner,
including predecessor-specific phi uses. Settlement validates the result before
resuming on the single execution owner. No worker may resume user code or mutate
execution globals. Running native code obeys the host collection contract;
suspended frames remain explicit roots. Cancellation, failure and reclamation
must release captures and dependency ownership exactly once.

The binary layout of this boundary is not yet published. Its contracts must be
implemented and tested before extending generated code. The old scalar native
entry and split product host boundaries are migration evidence, not permanent
adapters. Remove replaced production paths after equivalent owner and workload
acceptance; do not claim completion while unsupported user functions silently
remain on a different execution path.

## Mature implementation comparison

[Swift Task ABI source](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/ABI/Task.h)
keeps scheduling and continuation identity together and documents executor
ownership of enqueued job state. VJ can adopt explicit continuation ownership
without adopting Swift's calling convention, allocator or priority system.
[LLVM coroutine lowering](https://llvm.org/docs/Coroutines.html) separates entry,
suspension, continuation and frame storage; values live across suspension must be
preserved. Returned-continuation and async lowering require frontend control over
the ABI. VJ must connect this mechanism to its checked liveness, Task tags and
single-owner scheduler; compiler intrinsics alone do not provide those contracts.

An explicit checked-CFG state machine provides a direct migration from existing
resume behavior with visible root maps. LLVM coroutine splitting may improve
native optimization but adds frame allocation and destruction responsibilities.
Compare their generated code, compilation cost and owner behavior after the common
execution boundary exists. Neither choice is implemented or measured here.

## Artifact and five-strategy requirements

Complete AOT must compile the entire selected executable program, including async
continuations, globals and closures, and execute without a compiler worker or
user-function interpreter fallback. Runtime host services remain native services.
Its artifact must record target/data layout, compiler/runtime/entry ABI versions,
checked type/layout/function tables, initialization order, source graph identities
and relocatable constant references. Process-local arena IDs, session symbols and
addresses cannot be serialized as portable identities.

The ordinary source command must perform complete static validation before effects
on a cold source run. A normal compiler-produced artifact can be admitted only by
the same product owner after validating its source/ABI dependencies. A changed
uncalled body must invalidate it and fail checking before effects. No prepared
benchmark route or request-count selector belongs in the design. Report cold
source compilation and valid-artifact startup separately; full AOT cold latency
may fail the Node boundary and must be published rather than hidden behind the
current partial-AOT scores. Other C++ strategies remain independently selectable.

## Implementation order and acceptance

1. Implement one checked program/execution owner and one typed host boundary for
   synchronous results and Task production. Cover owner/arena mismatch, globals,
   captures, initialization, reentry and failure; then remove split ownership.
2. Implement backend-independent start/resume/frame/root contracts and demonstrate
   hot Task launch, multiple suspension, phi liveness, result rejection,
   cancellation, caught/uncaught failures and reclamation through that owner.
3. Generate native resumable code and complete opcode coverage, then emit and
   admit a complete artifact through the ordinary product command. Prove that no
   user-function interpreter fallback or compiler activity remains after admission.
4. Rebuild all five flags and repeat equivalent application correctness, lifecycle,
   cold/warm startup and short/long runtime comparisons. Extend route and language
   coverage before claiming full goal acceptance. Preserve per-metric losses and
   unknowns; no hypothetical gain or completion percentage is assigned.

Evidence prefix: `docs/plan/evidence/cpp-aot-coverage-audit-2026-10-02-*`.
No production source or Rust/Cargo code changed during this audit. The active goal
remains incomplete; this audit changes the next work from scalar admission changes
to the shared checked execution and host owner.


## Subsequent running-CPU evidence and detailed state contract

The [running-thread diagnostic](vj-cpp-running-cpu-attribution-2026-10-02.md)
provides qualified release CPU samples with waiting threads disabled. It supports
prioritizing the common execution boundary while preserving sampling/symbol
limits; it does not assign a percentage of the Node gap. The
[canonical state contract](vj-cpp-program-execution-state-contract-2026-10-02.md)
defines program/instance identity, globals/captures, activation transitions,
roots, failure modes and complete replacement acceptance. Both are design and
cost evidence; native global/capture/resume implementation remains incomplete.
