# Job Environment Ownership Design

Date: 2026-10-10
Status: Selected design; implementation and acceptance are staged below.

## Purpose and evidence

Captured backend callbacks and shared state must execute through job-owned storage.
The current environment executor requires registered frames and activation objects.
Its cells retain a separately allocated ComponentOwnedValue on every replacement;
its closures retain one owned object per copied capture. These are source findings,
not a measured CPU attribution or a product performance claim.

Go represents a function value with a code word followed by function-specific data
([official runtime source](https://go.dev/src/runtime/runtime2.go)). Lua shares open
upvalues and relocates their values when closing the originating stack scope
([official implementation](https://www.lua.org/source/5.4/lfunc.c.html)). VJ adopts the
separation between code identity, copied capture storage and shared variable identity.
It does not adopt pointers into mutable job stacks: independent jobs and suspension
would require additional relocation/closing rules. Shared captures use stable managed
cells; copied captures own canonical component words.

## Selected cell representation

One cell owns its canonical type word, initialized state and one flat allocation
containing current words followed by an equally sized staging range. Width is frozen
at cell creation. A zero-width cell still distinguishes uninitialized from initialized.
No owned-value object is replaced per write. The environment owner retains reusable
traversal scratch; joint GC walks committed words only, never staging contents.

Assignment receives either an exact active ValueConstruction or a lexical
ComponentValueAccess::CanonicalValue. Construction assignment validates completeness,
commits words and consumes/unregisters the input only after successful publication.
It must not allocate a temporary sealed owned-value object. Canonical assignment
requires the same shape/reference owners, unchanged physical-borrow epoch and exact
cell type. It uses the existing canonical proof contract: no caller may retain the
proof or collect/reenter during its borrow. Both entrances share one nonallocating
staged publication kernel. Invalid inputs leave committed words and initialization
unchanged; callback exceptions occur before publication.

The environment remains thread-owned and bound to exact ConstructionRoots and
ComponentReferenceOwner domains. Cell identity retains arena/slot/generation checks.
Cells and closures remain managed graph nodes, not unconditional roots. Cell-to-
closure cycles are traced once and collected when unreachable.

## Job bindings and closure migration

Shared-local classifications must be determined before frame layout is frozen.
Promoted locals receive dense payload slots in job storage; metadata maps local
values to those slots. Binding a cell clears the inline initialized flag and ordinary
typed access must reject that shadow. GC traces bound cell handles while their frame
lives; returning or cancelling the frame retires bindings without closing pointers
into job memory. Captured invocation installation is staged before caller publication.

Copied closure captures will use one flat tuple with frozen offsets and canonical
shapes; shared captures store cell handles. Callable identities preserve their exact
logical environment authority. Do not substitute a pointer or reuse an ID across
stores. The existing global closure identity namespace remains until a separate
handle design preserves these properties. Indirect selection authenticates callable,
signature, target and capture plan before synchronous entry or async preparation.

Native event entry creates a real job root, not a synthetic source caller or a
registered-frame adapter. Its binding retains code/environment identity once; input
and escaped result ownership remain explicit. Producer completion and native callback
completion require different result contracts and must be designed before integration.

## Implementation order and gates

1. Replace shared-cell storage and add canonical assignment, preserving construction
   consumption and joint tracing. Validate zero/multiword values, aliases, stale and
   foreign proofs, invalidated epochs, frozen/wrong-thread mutation, failure atomicity,
   allocation-disabled writes/reads and cell/closure cycles.
2. Freeze job cell-binding layout and enforce inline exclusion in all access/copy paths.
3. Flatten copied capture ownership and replace environment execution through typed
   job borrows, without per-capture activation or constructor wrappers.
4. Integrate indirect synchronous/asynchronous calls, capture installation and joint GC.
5. Integrate native event roots and native host Effects, then select ordinary product
   execution only after semantic and representative-workload gates.

This is one migration toward the complete product owner. Component gates do not
establish throughput, latency or startup parity. New-owner performance remains
unknown until ordinary `vj run app.vj` completes equivalent scored applications.

## Binding layout implementation contract

Source inspection confirms that shared-local classification currently follows frame
freezing. The replacement must compute the classification over admitted capture
tables before creating any function frame layout or call target. The immutable
layout will map shared local value indices to dense binding indices, with an
explicit absent sentinel for ordinary values. Each binding stores a cell payload;
its arena identity is retained once by the exact job environment owner. A zero
payload denotes an unbound local, including zero-width local values.

Binding storage follows the existing traversal range so component, staging and
flag offsets remain derived from one immutable layout. Storage admission must
include the binding width in its overflow and maximum-word checks. New frames
zero bindings before exposing a handle. This layout does not introduce a second
mutable local value owner: a bound local has a cleared inline initialized flag.

All generic publication, transfer, return, native execution and parallel-copy
entrances must reject a bound local before touching component words. Environment
load/store operations are the only entrances that read or replace that local.
Root enumeration includes bound cell handles independently of inline initialized
flags and until the frame is retired, while ordinary inline references continue
to use the admitted liveness map. Collection freezes the environment and job
owners together; a frame pop must never free a cell still reachable from a closure.

Capture installation must validate every destination, type and cell identity
before any caller result or execution cursor is published. A partial failure may
leave unpublished managed objects for collection, but must not expose a runnable
child or replace an existing binding. Required checks include shared parameter
promotion, multiple closures sharing one cell, nested synchronous and independent
async calls, cancellation, collection at suspension, and zero-width captures.
This section defines the next implementation contract; it is not implemented
or accepted by the current shared-cell acquisition.

## Shared-cell checkpoint

The shared-cell storage stage passes forty normal and forty ASan/UBSan gates,
with sixty-three source pins authenticated in the retained acquisition. See
[acceptance evidence](../plan/evidence/job-environment-cell-root-gates-1791624396289299000/README.md).
The existing environment cycle and execution tests pass; full job capture bindings
and direct invalidated-epoch/projection coverage remain pending. Generated
products are retired. No product performance improvement is inferred.

## Binding classification candidate

Shared-local classification now precedes frame and call-target freezing in
CheckedComponentProgram. Each function receives its precomputed classification
by move; the former post-freeze mutation is removed. A C++20 cell-access source
syntax check passes. Dense binding layout and execution storage are not yet
implemented, and the prior forty-plus-forty acceptance belongs to the preceding
source generation. This candidate must receive fresh correctness evidence.

## Dense binding layout candidate

ComponentFrameLayout now admits dense shared-value binding indices. Payload
slots follow traversal storage and contribute to total frame words. The existing
max_words representation budget covers component payload plus binding payload;
flags and traversal scratch remain derived from bounded admitted type metadata.
Admission rejects duplicate, hole and out-of-range bindings and budget exhaustion.
Zero-width shared values still receive independent binding slots. Functions pass
their shared local SSA/local indices before frame freezing.

The C++ reviewer approved these prerequisites. Four targeted normal and
ASan/UBSan gates are running in
[the candidate acquisition](../plan/evidence/job-binding-layout-gates-1791625396011322000/validation.json).
Reserved binding words are not yet installed or read; job environment operations,
access exclusion and GC tracing remain implementation work. No current-generation
forty-test acceptance or product performance improvement is claimed.

The dense layout prerequisite now passes all four normal and four ASan/UBSan gates. Sixty-three source pins are authenticated and 44,900,419 bytes of generated products are retired. Runtime binding behavior and product performance remain pending.

## Job binding access candidate

Job frame creation now zeros every reserved binding payload before publishing
a handle. All six job typed-access entrances pass the immutable layout binding
range into ComponentValueAccess. Its range check rejects an installed shared
binding before reading or publishing inline component words. Existing registered
frame cell checks remain scoped to their historical owner during replacement.

A job-frame C++20 syntax check passes. No binding installation entrance exists
yet, so these reserved words remain zero. Raw job publication/transfer paths,
native execution and root enumeration must be integrated with binding ownership
before any bound-local execution is accepted. Environment operations and captured
job calls remain incomplete; no performance benefit is claimed.

## Shared-local execution candidate

An unstarted job can retain its exact environment and construction-root owners
once; independent async preparations inherit those owners. Actual pending shared
LOAD_LOCAL and STORE_LOCAL Effects validate the cursor, layout binding and type,
then perform the cell transfer. New bindings are published and inline initialized
flags cleared only after successful transfer. Failed transfer marks the execution
failed; exceptions propagate after marking it failed. A newly allocated cell from
an unsuccessful unpublished transfer remains collectible.

Stores use canonical lexical assignment without a new ValueConstruction. Loads
currently use ordinary typed publication and therefore validate reference words;
removing that validation requires a separate authenticated environment borrow
proof. Binding handles are enumerated independently of inline flags until frame
retirement. Raw publication, value reads and cross-frame transfers reject bound
locals, in addition to the common typed-access checks. Collection must freeze the
job and construction/environment domains together.

The expanded cell-access test runs actual record/function shared stores and a
record load, rejects inline reads, and traces bindings through joint collection.
Four normal and ASan/UBSan gates are running in
[the acquisition](../plan/evidence/job-shared-local-gates-1791625934021164000/validation.json).
Closure creation, capture installation, indirect invocation, native event entry,
capacity collection/retry and full ordinary-product integration remain incomplete.
No product performance gain is claimed.

The shared-local candidate passes four normal and four ASan/UBSan gates. An
immediate five-test successor adds a dedicated first-load promotion fixture,
allocation-disabled writes changing 42 to 99 and back to 42, per-write content
checks, stable cell identity, collection after frame retirement, foreign root
rejection and capacity-failure preservation of the unbound inline local.
The successor is running; product performance and complete captures remain
unaccepted. Predecessor build storage is covered by an authenticated successor
lease and will be retired when that successor no longer requires it.

## Shared-local acceptance checkpoint

Five normal and five ASan/UBSan component gates pass with sixty-four source
identities authenticated. The actual first-load, distinct repeated-write, binding
identity and capacity-failure cases are accepted at this component boundary.
[Evidence](../plan/evidence/job-shared-local-complete-gates-1791626152757938000/README.md)
retains exact populations, ownership receipts and binary identities. Generated
products totaling 63,432,632 bytes are retired. Flattened copied captures, closure
creation, indirect/native integration and ordinary-product performance remain
unaccepted.

## Flat capture layout candidate

Each admitted closure capture now has a frozen payload offset and word width.
A shared capture contributes one cell payload word, whose arena belongs to the
environment owner; a copied capture contributes its canonical component width.
Zero-width copied captures contribute no words but retain their distinct capture
index and type. The closure site records the aggregate payload width. Canonical
type checks and subtraction-based budget admission precede offset publication.

This metadata enables one immutable capture payload without per-capture owned
objects. The next change must replace closure retention, reader views and joint
tracing together, then replace creation with a canonical job borrow builder.
The current retained closure representation still owns individual snapshots;
this candidate is a layout prerequisite, not completion of that replacement.
The cell-access test checks dense offsets, widths and totals; its syntax check
passes. Fresh runtime regression and zero-width copied-capture evidence remain
required. No product performance improvement is claimed.

## Flat retained capture candidate

Closure retention now owns its site identity and one vector of canonical payload
words. It no longer retains a ComponentOwnedValue for each copied capture. Existing
creation inputs are validated first and copied into frozen offsets before identity
and map publication. Reader callbacks receive a noncopyable lexical view exposing
word spans and reconstructed shared cell handles. Existing invocation readers and
joint GC use this flat representation; GC walks copied words with reusable type
traversal scratch instead of per-capture root objects.

Environment store, execution, indirect-call and native-callable sources pass C++20
syntax checks. The C++ reviewer approved the ownership migration.
[Forty-one normal and ASan/UBSan gates](../plan/evidence/job-flat-capture-gates-1791626600390422000/validation.json)
are running with fixed source identities. Fresh runtime acceptance remains pending.
The creation entrance still consumes temporary owned snapshots from the historical
executor; replacing creation through a direct canonical job builder is required
to eliminate those intermediate allocations. Zero-width copied capture regression
coverage, direct job closure creation, capture installation and product integration
remain incomplete. No CPU or startup benefit is inferred from this source change.

The full flat-capture normal population passes 41/41. Full ASan/UBSan gates remain
running. The independent zero-width copied/shared fixture passes normal and
ASan/UBSan execution with compilation dependencies, SDK metadata and tool identity
authenticated; its generated products are retired. See
[zero-width acceptance](../plan/evidence/zero-flat-capture-provenance-gates-1791627321152013000/README.md).
This does not replace full regression or ordinary-product acceptance.

## Direct job closure creation contract

The direct creation entrance must build the already selected flat closure payload
from one lexical job storage borrow. A stack-local, noncopyable writer owns the
next frozen capture index, accepts only its expected capture kind/type and must
consume every capture before identity publication. It must not expose a mutable
word span or accept arbitrary raw copied words. Copied inline values require the
existing canonical borrow proof with exact shape/reference owners and a valid
epoch. Shared values require an exact managed cell identity.

A copied capture can originate from a local that has already been promoted to a
shared cell. Reading that value by reentering borrow_cell while the environment
creation owner is busy would fail. The writer therefore needs a distinct trusted
copy-from-cell operation within the same environment owner: resolve and validate
the exact cell type, require initialization, then copy committed canonical words
into the frozen destination. This uses the same publication invariant as a copied
inline proof and must not fabricate a frame or a ValueConstruction.

Shared source locals are promoted before flat closure construction. Promotion
commits a cell's initial value before clearing the inline flag and installing its
binding. Repeated captures of one shared local reuse that binding. Failed creation
must not publish a callable or advance the job cursor. Any earlier promotion
retains the same logical local value and stays rooted until frame retirement;
unpublished managed allocations remain collectible. Allocation failure marks
execution failed and propagates to the existing producer settlement owner.

The environment holds its mutation guard across the writer callback, preventing
collection, reentry and publication from observing partial capture storage. The
writer's cursor and private payload are the only unpublished state. This is the
next implementation boundary; the current retained-capture acceptance does not
implement it.

## Flat retention acceptance checkpoint

All forty-one normal and forty-one ASan/UBSan component gates pass.
[The acquisition](../plan/evidence/job-flat-capture-gates-1791626600390422000/README.md)
authenticates sixty-six selected source pins and exact test populations.
Generated products totaling 694,362,073 bytes are retired. Complete dependency
and tool provenance is outside this acquisition; independent zero-width evidence
captures its project dependency closure and tool/SDK metadata separately.
Direct job creation, capture installation, indirect/native integration and ordinary
product performance remain unaccepted.

## Direct job closure checkpoint

ComponentJobFrames now completes the actual pending MAKE_CLOSURE Effect from its frozen site. Shared locals are promoted before the environment builder enters its mutation scope; promotion commits the cell before clearing inline initialization. Copied inline values enter through canonical proofs; promoted copied values use committed cell snapshots. Only a complete builder result is published to the typed SSA destination and advances the cursor. Failures mark the job failed; earlier promotions retain the same logical value and remain frame roots. No temporary ComponentOwnedValue or ValueConstruction is created per capture.

The initial normal/ASan/UBSan gate covers an existing shared binding and authenticated callable result publication, not every creation branch. First-promotion, copied captures, partial-promotion failure and indirect invocation integration remain pending. See the [checkpoint evidence](../plan/evidence/job-direct-closure-gates-1791628673569494000/README.md). Ordinary-product performance remains unmeasured for this owner.

## First closure promotion and allocation failure acceptance

The direct job owner passes normal and ASan/UBSan gates for two shared locals first promoted by MAKE_CLOSURE and two inline copied captures. All fourteen operator-new positions observed in successful creation are independently faulted. Each failure prevents result publication and further execution; partial promotions retain the same logical values and remain joint GC roots until frame retirement. This is component correctness acceptance, not product performance or captured invocation acceptance. See [the authenticated acquisition](../plan/evidence/job-closure-typed-sweep-gates-1791628952059179000/README.md). Copied captures from already promoted sources and indirect invocation remain required integration work.

## Selected synchronous indirect-call contract

Indirect entry authenticates the actual pending instruction, frozen call site, initialized function SSA value, exact logical reference authority, signature and selected body. Closure selection reads its immutable plan under an environment borrow; plain function identities require a non-capture body. Asynchronous targets are rejected by the synchronous entrance. No callable proof or capture span escapes a lexical borrow.

One internal call-entry kernel owns child allocation, parameter transfer, capture installation and call-edge publication for both direct and indirect entry. The unpublished child receives copied words and shared binding payloads directly in job storage. Partial initialization is permitted only in this private child; any failure or exception retires it before returning. Existing caller receiver initialization, cursor, sequence and phase remain unchanged until all child initialization succeeds. The closure remains rooted by the pending caller value; shared cells become child frame roots, and copied reference words follow the normal liveness map. No registered-frame adapter or per-capture owned-value object is introduced.

Acceptance requires actual indirect instructions for shared and copied captures, executed returns, stable shared identities, GC during suspension, stale/foreign/signature rejection, allocation failures with unchanged callers, and direct-call regression gates. Async preparation and native callback roots remain separate integration stages with the same authentication and publication requirements.

## Synchronous captured invocation checkpoint

The common job call-entry kernel now stages parameters and shared/copied captures in an unpublished child before committing the caller transition. Actual shared and copied indirect calls pass normal and ASan/UBSan execution, joint GC in entered child state, executed Return and parent resumption. No per-capture owned objects or registered-frame adapter is used. See [the checkpoint](../plan/evidence/job-indirect-capture-gates-1791629234514688000/README.md). Call-entry allocation faults, rejection cases, direct-call regressions, scheduler automatic dispatch and asynchronous captured preparation remain pending. This evidence does not select the ordinary product or establish a performance improvement.

## Scheduler and async selection boundary

The current scheduler automatically enters direct synchronous calls, while indirect boundaries still return to its driver. Indirect selection must be shared between synchronous entry and async preparation before automatic dispatch is selected. The selected mechanism is one private immutable invocation description containing the exact frozen site, target body and optional logical closure identity, produced only from the current pending instruction under the job owner guard. Callability validation must not be repeated by a separate scheduler selector.

Capture installation must also become one private kernel usable for a child frame in the same job and a root frame in an unpublished async job. Both require the same program, reference and environment authority. Installation completes before synchronous caller transition or async Task/result publication; failed staging retires the private child. Async preparation must inherit environment/module/operation owners once and use the existing reservation, Task producer and ready-queue commit protocol. Scheduler dispatch selects synchronous entry versus async preparation using the admitted target's asynchronous contract. No synchronous rejection may be used as a fallback that misclassifies a valid async call as execution failure.

These are remaining design requirements, not implemented scheduler or async acceptance. Existing positive synchronous capture checks do not qualify these paths.

## Synchronous call-entry rollback checkpoint

Three normal and three ASan/UBSan gates now pass indirect shared/copied child entry, injected callable-authority rejection, all four observed child-entry operator-new failure positions, unchanged parent/receiver state and successful retry of the same pending call. Existing direct executed-call/cursor and frame-call protocol tests pass for the shared kernel. These fixtures do not allocate during scalar capture copying and do not cover arbitrary host validation failures or the complete negative callable matrix. See [the authenticated checkpoint](../plan/evidence/job-indirect-rollback-regression-gates-1791629422841408000/README.md). Scheduler and async shared-selection integration remain pending.

## Unified async capture checkpoint

Synchronous entry and async preparation now share private Invocation selection and destination-owned capture installation. Async captured execution binding is private to preparation; the public root entrance continues rejecting captured code. Capture installation precedes Task producer binding and publication. Commit verifies the exact indirect site and current callable payload together with the existing parent sequence/cursor protocol. Scheduler MAKE_CLOSURE and shared-local Effects call their job owner and preserve quantum accounting.

Three normal and three ASan/UBSan gates pass shared/copied preparation, GC while reserved, allocation-free commit, parent retirement and independent child Task completion, plus existing sync/direct-call gates. See [the checkpoint](../plan/evidence/job-async-capture-gates-1791629852476283000/README.md). Automatic indirect dispatch, async failure/replay and wider scheduler/native/product acceptance remain pending; new-owner performance is unknown.

## Automatic indirect dispatch checkpoint

Scheduler indirect boundaries now produce one Invocation under the job owner guard. The target's admitted asynchronous contract selects common synchronous child entry or async reserve/prepare/commit. Private resolved invocation input is validated against the pending frozen site and selected body; async commit still checks the live callable payload and parent sequence. No separate scheduler callable selector or synchronous-rejection fallback is introduced.

Four combinations (shared/copied captures and synchronous/asynchronous targets) pass normal and ASan/UBSan execution inside real admitted async roots at quantum one, with joint GC after every step. See [the checkpoint](../plan/evidence/job-automatic-indirect-gates-1791630193596091000/README.md). Wider call/queue/await/spawn regression acquisition is running; async preparation failure/replay and native/product acceptance remain pending.

## Remaining asynchronous failure gates

Fault each operator-new position reached by successful shared and copied async preparation. Every failure must leave the parent cursor, sequence and Task receiver unchanged, retire the private child and unpublished producer, and allow preparation of the same pending call to succeed. The same reservation must reject duplicate preparation without replacing its existing private owner. Committed reservations must reject replay without creating a second ready entry or publishing a second Task. Cancelling a committed ready job must settle its existing producer and retire capture roots exactly once. Joint collection before publication and after retirement must cover managed reference words as well as scalar capture contents.

These are required next gates, not acceptance claims. Existing creation/synchronous entry sweeps do not substitute for asynchronous publication and cancellation evidence.

## Scheduler regression acceptance

Automatic indirect dispatch now passes seven normal and seven ASan/UBSan gates, including scheduler calls, queue, await and spawn alongside closure/frame execution. The same generation passes all four shared/copied and synchronous/asynchronous scheduled combinations at quantum one with joint GC after each step. See [the retained acquisition](../plan/evidence/job-indirect-scheduler-regression-gates-1791630285742249000/README.md). Generated products are retired. Async preparation failure/replay/cancellation, managed-reference capture breadth and native/product acceptance remain pending; no product performance conclusion is drawn.

## Scheduler cancellation ownership checkpoint

Scheduler cancellation now settles a committed job's root producer through the
job owner before releasing its slot. The producer is marked settled exactly
once, outstanding frame waits are cleared, queued ready work is unlinked, and
the slot generation is invalidated. This applies to ready, running and waiting
jobs; a still-reserved preparation continues to use its move-only reservation
rollback and does not publish a Task. Shared and copied captured scheduled jobs
now exercise cancellation and verify the resulting Task is `Cancelled` with no
second queue entry.

The focused C++ component test was rebuilt with the repository CMake target and
passed after this change. This is a lifecycle correctness checkpoint only. It
does not qualify managed reference capture breadth, the complete application,
startup, or sustained product performance.

## Async preparation rollback checkpoint

The focused async captured-invocation fixture now faults every operator-new
position observed during successful shared and copied preparation. Each fault
leaves the parent at its original depth with its Task receiver uninitialized;
the same live reservation can prepare successfully afterward. A second prepare
on an already prepared reservation is rejected without replacing its private
child. The test then commits and executes the retried preparation through the
normal scheduler path. This validates preparation rollback and duplicate
admission, but does not yet cover managed reference capture breadth or the
full retained acquisition harness.

## Managed Task capture checkpoint

A dedicated admitted C++ fixture now covers the missing cross-domain reference
shape: a copied closure capture contains a Task handle, the fulfilled Task owns
a record containing a heap string, and joint collection is run with the closure
as the only external root. The string remains reachable through the Task result
while the closure is live. After the closure is released, a second collection
reclaims both the Task entry and the string. This complements the existing
record, string and function capture checks and does not establish ordinary
product integration or performance parity.
