# Atomic code and submission publication

Status: implementation contract. Public incremental source admission and REPL
integration are incomplete. This refines the persistent-session decision rather
than changing language semantics or activating Rust fallback.

## Confirmed owning gap

`prepare_program_revision` stages globals and functions. Scheduler submission
currently happens after publication and allocates an execution, activation,
Task slot and ready-queue entry. Failure then cannot restore the accepted frontend
scope. The product must prepare its root in the same transaction as the code.
Replaying accumulated source would also repeat initialization and is rejected.

The current `std::deque` ready queue has no reserve operation. Copying the entire
queue per cell adds cost proportional to unrelated background work; publishing
a special priority root changes FIFO ordering. Neither is the selected mechanism.

## Mature mechanisms and selected adaptation

[Go's scheduler source](https://go.dev/src/runtime/proc.go), inspected on
2026-10-05, publishes entries into preallocated indexed queue storage. Its local
queue has bounded capacity, owner and synchronization rules plus overflow handling.
VJ adopts indexed FIFO storage with capacity prepared before publication. VJ's
serialized owner needs no Go work-stealing or atomic head/tail protocol. A growable
ring reserves storage geometrically and preserves existing FIFO order on growth.
Go's fixed local queue and global overflow policy are not copied into VJ.

[Clang's interpreter](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Interpreter/Interpreter.cpp)
separates parsing from executing the resulting partial translation unit. That
supports VJ's existing admission/execution separation; it does not supply VJ's
combined scheduler and frontend transaction. These moving sources are research
references, not pinned build dependencies or evidence of VJ acceptance.

## Transaction and lifecycle

One internal prepared-submission object binds the exact scheduler, candidate
code revision, global instance, arenas and generated zero-argument cell entry.
The entry must be in the newly admitted tail. Callers cannot authorize provisional
code with a boolean flag or an unrelated equal-shaped layout.

Preparation stages the code/global revision, constructs the candidate activation
without executing it, reserves Task/generation and active-execution storage, and
reserves one FIFO queue entry. An available Task slot is selected without consuming
the free list. The candidate Task and activation remain privately owned. Their
roots are not added to the accepted scheduler's observable Task domain yet.
Capacity growth is allowed during preparation; logical publication is not.

The pending lease excludes scheduler driving, submission, spawn, external Task
creation/settlement/rejection and cancellation. Host workers may complete external
effects, but the serialized product owner queues their notifications until the
transaction ends. Read-only inspection of accepted settled results may remain
available. Every mutating entry must enforce this boundary, including paths that
do not currently check function admission.

Commit performs only nonthrowing code/global publication, reserved Task storage
appends or slot installation, active-execution registration, FIFO insertion and
root replacement. It allocates nothing, calls no host/compiler/user callback and
runs no code. The transaction boundary is serialized; partial state cannot be
observed. Execution begins only after frontend/type/literal/source publication
also commits through the enclosing product transaction.

Abandonment destroys the candidate activation before withdrawing its code lease,
then releases the scheduler exclusion. The previous root, free-slot membership,
ready entries, globals and code identities remain unchanged. A committed predecessor
must not unlock a later pending lease. Runtime failure after commit preserves
performed effects and never automatically retries the cell. The owner and program
outlive active leases; reset/close first abandon a pending candidate.

## Component order and acceptance

1. Implement a private reservable FIFO queue. Validate empty/wrapped/grown queues,
   preserved order, abandoned reservation, allocation failure and no-allocation
   insertion after reservation. This alone does not qualify submission publication.
2. Replace the scheduler queue without changing ordering. Verify existing scheduler
   submission, host settlement, cancellation and representative application paths.
3. Add combined code/root preparation and guards. Exercise abandon/commit/repeated
   commit, new globals, old code references, background tasks, failed reservation,
   wrong owner/arena/entry and a committed predecessor surviving another lease.
   Verify all five build-selected strategies and allocation-free commit.
4. Connect accepted frontend scopes, types, layouts, literals and source ownership
   to the transaction. Route public REPL through it, then accept scripted error
   status, preserved bindings, exactly-once effects, Tasks while waiting for input,
   reset and shutdown. Debug and default cutover remain separate product gates.

This work enables stateful backend exploration and automation diagnosis with
explicit failure and lifetime contracts. The queue and transaction belong in the
engine core; the REPL transport belongs in product tooling. Complexity cost is a
reserved FIFO and one serialized admission lease, not a second execution owner.
No application performance gain is claimed. Queue and scheduler changes require
fresh ordinary correctness and equivalent workload measurement before product
acceptance; historical five-strategy results remain tied to their original bytes.

## Aggregate registration publication boundary

Source inspection after the scheduler gates found that `CheckedAggregateLayouts::bind` calls `ValueStore::register_aggregate_layouts`, which publishes the layout tail immediately. A later code/root preparation failure cannot abandon that published tail. This is an owning admission gap, not a measured application hotspot.

The selected mechanism extends the same prepare/commit lifetime used by code revisions and LLVM ORC resource ownership: candidate descriptors and identities are privately owned, capacity is reserved before publication, abandonment releases private state, and commit publishes without allocation or callbacks. ORC is a lifetime reference, not a layout implementation dependency. Existing eager registration must use this same transaction rather than retain a second mutation path.

A ValueStore owns an append-only immutable aggregate catalogue. One pending layout lease excludes every other layout registration; existing heap values and accepted layouts remain usable. Candidate IDs cannot construct runtime values before commit. The store outlives its lease. A committed lease releases exclusion and may outlive a later pending lease without unlocking it. Preparation validates recursive and cross-kind edges against the accepted prefix plus the exact private tail, stages descriptor storage and returned IDs, then geometrically reserves catalogue capacity. Commit moves only staged descriptors into reserved storage. Failure preserves accepted count/IDs/values; private capacity growth is allowed.

This component does not freeze general heap allocation or collection. The enclosing product/scheduler publication boundary must provide their serialized exclusion and prepare literal roots separately. The checked-layout binder must expose preparation so the product transaction can coordinate it; ordinary one-shot binding prepares and immediately commits through the same mechanism. Nominal/session type remapping and accepted frontend scopes remain subsequent boundaries.

Acceptance covers recursive Record/Array/Variant references, wrong-kind and duplicate-tag rejection, invisible candidate IDs, abandonment, nested registration rejection, scalar allocation failure, allocation-free repeated commit, old values, and a committed predecessor surviving a later pending lease. Standalone component gates are followed by shared checked-layout binding and scheduler regressions, then exact ordinary-product and representative-workload reacquisition before cutover. No performance gain is claimed from this design.

## Literal roots in combined submission publication

The scheduler's accepted persistent roots are populated only at initial heap attachment. New STRING_CONSTANT instructions hold heap handles, but a newly prepared activation has not loaded them into live slots. Collection between commit and first execution therefore needs the candidate literal pool in the persistent root catalogue. Registering roots later is unsafe, and the existing host-root setter is correctly excluded while a scheduler lease is pending.

The combined lease will validate owned String roots, privately copy the candidate root tail, and reserve persistent-root storage and an owned-handle index. Materialized candidate string constants must name a supplied root or an already accepted persistent heap root; otherwise admission is rejected. The accepted index avoids scanning the complete literal prefix per new constant. Preparation may increase capacity but publishes neither roots nor index membership. Commit appends the reserved root tail and merges preallocated index nodes alongside code/global/Task publication, without allocation, callbacks or execution. Abandonment removes the private root tail and code revision; unreferenced preparation-created strings remain ordinary tracing-heap garbage, reclaimable at the next owner collection. Layout IDs are permanent catalogue entries and require their separate explicit transaction.

Literal pool binding allocates immutable strings before this synchronous lease. The enclosing product owner performs no collection or user callback during preparation and retains the bound instruction buffers until code preparation has consumed them. Accepted roots remain pinned for accepted code lifetime, including constants in currently inactive functions. General host roots retain their separate lifecycle. The existing immutable initial constant pool remains valid; old roots are not copied per submission. Source-pool ownership and session type/function/global remapping remain subsequent product integration boundaries.

Acceptance must reject foreign/non-String roots and missing constant coverage, preserve the old root catalogue on rejection/abandonment, forbid collection during a pending lease, demonstrate successful collection before the first instruction executes, and retain accepted inactive-code constants after the root result changes. Scalar allocation failure and no-allocation commit remain required. These are correctness gates, not performance results.
