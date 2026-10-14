# Canonical C++ Program and Execution State Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: full contract selected; immutable global-state layout component accepted.
Complete native/shared continuation integration is not implemented or measured.
Scope: C++ execution strategies only. Rust, Cargo and Rust FFI remain unchanged.

## Current-source failure of the shared boundary

At the diagnostic revision, `StrategyCallExecutor::dispatch` discarded the
`ProgramInstance` pointer. The accepted [strategy-entry component](vj-cpp-native-state-entry-five-result-2026-10-02.md)
now authenticates its layout and arenas before compilation or effects. Generated
native bodies still lack shared instance state. `StrategyProgramSubset` copies/remaps functions without global descriptors.
`native_program.cpp::copy_program_view` rejects nonempty global and initializer
tables and sets instruction global_slot to zero. The typed execution owner holds
initialized globals and captures, whereas native execution receives only host,
arena and root context. These are source-confirmed coverage restrictions, not
measured shares of request CPU. Removing admission exclusions alone is unsafe.

At the diagnostic revision, `create_program_execution` checked shared global
slot count, which did not prove program-state or arena identity. The accepted
[immutable layout component](vj-cpp-program-state-layout-five-result-2026-10-02.md)
now authenticates layout identity and both arenas before body materialization.
It replaces duplicate global type tables; it does not implement canonical full
function/closure identity or native state entry. The goal remains complete
program execution through every selected strategy, including async continuations;
passing the synchronous subset is not final acceptance.

## Mature mechanisms and the applicable design

[V8 Sparkplug](https://v8.dev/blog/sparkplug) preserves interpreter-compatible
frames and the common function/context calling convention. This reduces frame
translation and lets existing stack-walking machinery understand baseline code.
VJ should share canonical execution state and liveness/root descriptions across
strategies. It should not duplicate V8's tagged registers or JavaScript semantics.
Its cost is a constrained baseline frame layout; optimizing code may need separate
register allocation while retaining explicit root and continuation metadata.

[Go coroutine runtime](https://go.dev/src/runtime/coro.go) records transfer state
and validates thread-lock relationships rather than treating resumption as an
arbitrary callback. VJ should authenticate ready/wait/resume transitions on its
single execution owner. Go's coroutine transfer mechanism is not a substitute for
VJ's external-I/O Task settlement, cancellation or result checks.

[LLVM coroutines](https://llvm.org/docs/Coroutines.html) separate entry, suspension,
resume and destruction. VJ already owns checked CFG liveness, so an explicit
lowered state machine is the first implementation direction: its frame and root
maps can be compared directly with the existing checked execution semantics.
LLVM coroutine splitting remains an alternative after equivalent lifecycle and
compilation-cost evidence. No expected speedup is assigned to either mechanism.

## Selected owner model

1. An immutable checked program owns canonical function/type/global/layout IDs,
   dependency initialization order, checked bodies, constants and code entries.
   Identity is an owner-issued token, not a filename, slot count, arena number,
   subset ordinal or raw serialized pointer. The token is process-local; artifacts
   reconstruct it after authenticating portable source and ABI identities.
2. An execution instance authenticates that program token and owns globals,
   captures/shared cells, value/Task arena identities and activation allocation.
   Multiple instances of the same program have separate mutable state. All Tasks
   belonging to one instance share that state. The instance outlives those Tasks.
3. The scheduler owns admission, runnable order, waiting edges and settlement.
   Workers may deliver completed host work but cannot resume user code, mutate
   execution globals or collect values concurrently with an active owner turn.
4. One typed host registration belongs to the execution owner. Compiled,
   interpreted and resumable entries borrow it; backends cannot select a second
   host implementation or independently replace the callback/context.

The native entry borrows an execution descriptor containing program identity,
instance identity, value and Task arena identities, active-frame/root descriptor
and host capability. It validates compatibility before entering user code.
Native-generated global access uses canonical slot IDs on the same instance; it
cannot own a cloned mutable global array. Function values carry canonical program,
function and capture identity. A closure cannot be decoded as a subset-local ID.

The old native execution context ABI must be versioned and replaced when this
boundary is implemented; old size/offset assertions and emitted-object fixtures
must fail explicitly for stale contexts. No new binary ABI is claimed here. All
native/JIT/AOT entry and reentry paths must migrate together, without a permanent
adapter retaining the old scalar-only product boundary.

## Activation and transition contract

A frame has authenticated program/instance/function identity, current checked
block and resume state, predecessor identity for phi selection, live spill slots,
root description, pending call result identity and terminal state. Baseline native
and interpreted frames use the same logical layout. Physical machine registers
may differ, but suspension publishes the checked live set before returning.

Entry/step returns one of completion, failure or suspension. Completion carries a
checked result. Failure carries the owned language failure state. Suspension
carries a dependency Task authenticated against the same Task arena and a checked
result identity; it does not restart entry or rerun module initializers. Producing
a Task is separate from suspending the caller. Ready admission is single-owner and
cannot recursively execute the continuation on a worker thread.

Phi operands are predecessor-specific. Values live across suspension follow the
checked liveness owner, including function/capture and Task identities. Roots
include initialized globals, captures, active frames, parked live spills and host
retained values. Terminal transitions release wait edges, captures and frame
ownership exactly once. Aborted HTTP requests retain their owned handler Task
until terminal settlement, as required by the current lifecycle contract.

## Failure rules and lifetime

Reject wrong program/instance/arena, stale capture, invalid global slot/type,
uninitialized global read, invalid resume state, incompatible settlement result,
repeated terminal transitions and execution after cancellation. Rejection must
precede mutation and effects; failed registration and state validation preserve
previous valid state. Caught failures resume at checked handlers; uncaught failures
settle the owning Task and release dependency ownership. Reentry borrows parent
root and state descriptors synchronously; no pointer to a temporary descriptor
may escape the invocation. Artifact loading must not restore process-local
addresses, tokens, capture handles or arena IDs.

## Replacement order and acceptance

First establish canonical program and instance identity with isolation and arena
checks. Then integrate native global access through that owner, preserving typed
initialization order. Add canonical closure/capture invocation, then shared
start/resume/root contracts, and finally complete native resumable generation.
Remove each displaced production owner after equivalent checks pass. Do not
expose unsupported operations by changing admission predicates ahead of ownership.

Component checks must cover same-program instance isolation; cross-program and
cross-arena rejection; shared child-Task globals; initialization exactly once;
closure capture lifetime and shared-cell mutation; nested/reentrant native calls;
multiple suspensions; edge-specific phi spills; managed values surviving collection;
checked settlement; cancellation; caught/uncaught failures and reclamation.

Ordinary product checks must run these behaviors through all five flags. Complete
AOT must execute all user functions without checked-CFG fallback or a compiler
worker after valid artifact admission. Cold source still performs complete static
checking before effects. Valid-artifact warm startup is a separate measurement.

The existing 19-path public-read corpus is insufficient for the final gate. Extend
equivalence to authenticated writes/media and application lifecycle, then repeat
cold/warm startup, throughput, p95, CPU/response, peak/end memory and long-duration
comparisons. Retain failing results. No implementation, performance improvement or
completion percentage is inferred from this design document.

## Cost evidence required before backend expansion claims

Use retained release products and the identical qualified workload. Collect
running-thread CPU stacks with waiting-thread recording disabled. Report sampled
window, PID/product/source identities, unknown native symbols and attribution
limits. Root interpreter, host/runtime, database, allocation/collection, transport
and compiler categories must be mutually exclusive for a top-level partition;
inclusive call-tree counts must not be summed as CPU percentages. Diagnostic
sampling overhead does not become a performance score. If unavailable, record
the actual tool failure and continue obtaining an equivalent CPU attribution.
