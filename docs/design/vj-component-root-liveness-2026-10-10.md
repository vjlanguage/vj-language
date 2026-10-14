# Component Root Liveness

Status: component and bounded full-source correctness accepted; ordinary product performance remains open.

## Evidence and owning defect

The standalone checked-source database lifecycle program reaches the typed heap
entry limit with 64 entries. The same program completes through the product
owner with its normal larger quota. `ComponentFrame::enumerate` currently traces
every initialized SSA value and local until the whole activation retires. It has
no execution-point liveness contract. Consequently, dead SQL rows, temporary
Strings and completed Tasks remain managed roots. The retained qualification
`component-database-source-qualification-1791574369424329000` contains this failure.
This explains retention at this owner; it does not quantify the overall Node CPU,
startup or RSS difference.

## Selected mechanism

[LLVM's statepoint model](https://llvm.org/docs/Statepoints.html) records live
managed locations at each collection point; nonmoving collection still requires
these live-location facts but does not require pointer relocation. Use the same
principle with VJ's canonical checked CFG and existing bit-set utility. The Rust
scope already has CFG liveness analysis; it remains unchanged. An old C++ boxed
interpreter also has liveness dataflow, but neither boxed storage nor its execution
selector is part of the component design.

Derive immutable maps when the checked component program is frozen. Include both
SSA values and locals, instruction/terminator uses, call operands, closure capture
sources and predecessor-specific phi inputs. Solve backward liveness across the
actual admitted control-flow graph, independent of block serialization order.
Store instruction-before and terminator maps plus incoming phi-edge maps. Costs
are bounded compiler dataflow and bit-set storage; startup cost must be measured
later on the ordinary product path. Do not rediscover liveness during collection.

## Ownership and safety

Only the exact activation can apply its program-bound map to its registered frame.
Before a session collection, prune dead initialized slots for every running,
pending or suspended activation in every job stack. Dead managed-reference reads become rejected
uninitialized reads, never stale managed references. Nonreference words remain
inspectable because retaining their scalar bits cannot retain managed storage. Preserve initialized slots
that liveness proves usable on any future path. Before phi transfer, retain the
incoming sources for the selected predecessor; after transfer, retain the target
values. Before calls and awaits, retain arguments, callee identity and future live
values. Returned frames retain the actual returned value.

Promoted shared-local cells retain their canonical binding owner until activation
retirement. Pruning cannot replace a cell before a later store: an escaped closure
may still observe that same mutable binding. Escaped closures retain their copied
captures or shared cells through the environment owner. Global and construction
roots keep their existing independent owners. Frame pruning and collection run
only on the idle execution owner before the registry freezes, without allocation
or source callbacks.

## Acceptance and migration

Implement maps and frame pruning in the checked component owner, apply them at
collection/return boundaries, and retain ordinary unactivated frame tracing for
construction and embedding owners that have no execution cursor. No alternate
execution selector or benchmark-specific quota is introduced. Validate loops,
phi edges, mutable locals, captures, managed calls, awaits, callback results,
root lifetime and allocation failure. Rerun the unchanged source lifecycle program
under the same 64-entry quota, then existing component regressions and sanitizers.
Full source and component results do not establish ordinary product performance.


## Implemented mechanism and acceptance

`ComponentRootLiveness` binds combined SSA/local maps once in the immutable
component program. The activation applies predecessor-specific entry maps or
instruction/terminator maps before collection. Session collection covers every
stack frame, including suspended parents. Return pruning retains the declared
result. Only dead reference-bearing slots are invalidated; scalar-only words do
not retain managed storage. Promoted cells retain binding identity as specified.

The original combined source program failed with `typed heap entry limit reached`
under a 64-entry standalone kernel in
`component-database-source-qualification-1791574369424329000`. The same source,
including 192 actual SQLite query rounds and all thirteen database contracts,
returns zero under the same quota after this root-liveness implementation. Both
normal component product execution and standalone kernel execution pass.

| Evidence | Verified result |
| --- | --- |
| `component-database-full-source-1791574711636996000` | Guarded frontend build and four source runs passed with exact zero-result checks; primary source pins remained unchanged. |
| `component-database-full-source-1791575318110892000` | Four source runs passed on the final production pruning revision, which preserves nonreference diagnostic words. All used the normal checked source graph and actual SQLite operations. |
| `component-root-final-qualification-1791575740278177000` | All 34 commands passed: final event/environment fixture compilation and linking, twenty normal component tests, and six ASan/UBSan root/session/capture tests. Unchanged native libraries and binaries were authenticated borrows from the retained producer generations; final fixture sources were rebuilt. Both source and borrowed-byte checks passed. |

The normal tests include HTTP lifecycle, clocks, persistent product sessions,
phi/local/call/capture dataflow, shared wake races, all typed database contracts,
native scheduling, capability authority, callbacks and cancellation, mutable and
snapshot captures, managed calls, frame construction/heap collection, and SQLite
cleanup/writer/connection regressions. Sanitized session tests cover those root
and lifetime owners, not the complete compiler or ordinary facade.

Existing tests accessed unreturned closure slots after session execution. That
behavior conflicts with precise lifetime retirement. Their bootstrap now explicitly
returns checked records containing the shared/snapshot closures, preserving
foreign-owner, capacity, mutation, snapshot and post-close lifetime assertions.
Admission remains strict. Malformed record fixtures, invalid hidden-slot reads,
compiler failures and source-fixture syntax failures remain archived as rejected
or superseded evidence rather than successful acceptance.

No Node-relative CPU, latency, startup, throughput or RSS conclusion follows from
these gates. Liveness map construction adds startup work, so ordinary source and
artifact startup require fresh measurement after product integration. Remaining
product work includes exact storage-profile/output policy propagation, supported
Host coverage, ordinary facade cutover, lifecycle regression and equivalent
performance qualification.
