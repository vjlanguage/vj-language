# Feedback-driven optimized checked generation: decision draft

Status: architecture direction approved by the user on 2026-11-02; not implemented
or verified. This document records a candidate
for the current ARM64 post-edit bottleneck, not an established performance gain.

## Evidence and ownership

Producer `dab0d25de1472130c42a43395e7f8ddad87f6cfa4be2404e69e17a61e487a722`
passed the current ARM64 replacement correctness gate. The warmed post-edit
screen's source/Node throughput interval includes 1.0. The instrumented owner
profile attributes its largest source-lane function scope to `updatePost`.
AOT admission uses `CheckedSourceProgram::republish_optimized` and records
313 leaf and 162 region rewrites; normal JIT currently publishes an optimized
machine-code version owned by the original `ComponentBaselineCode` catalog,
without those checked-table rewrites. The diagnostic workload's source and AOT
callee counts differ substantially. These observations do not prove that a
particular rewrite causes the performance difference.

Evidence: `docs/plan/evidence/aarch64-linux-post-hotcall-attribution-20261102-local/summary.json`,
`docs/plan/evidence/aarch64-linux-post-owner-profile-20261102-local/summary.json`,
and `docs/plan/evidence/aarch64-linux-blog-post-warm-completion-20261102-local/statistics.json`.
The cost profile is instrumented and overlapping, and its source/AOT timings
must not be presented as a measured speedup.

An analysis of the existing ten-pair post-edit screen found AOT/source median
throughput ratio 1.049, bootstrap 95% interval [0.983, 1.188], and p95 ratio
0.983, interval [0.503, 1.034]. Both intervals include parity; neither proves
an improvement. CPU ratio was 0.849 [0.819, 0.902], without the source screen's
tick-quantization envelope. AOT also changes artifact and native-image paths, so
this comparison cannot attribute the difference to the inliner. See
`docs/plan/evidence/aarch64-linux-post-hotcall-attribution-20261102-local/aot-source-analysis.json`.

V8's Maglev attaches interpreter-frame state to deoptimization points; LLVM
statepoints describe how live GC references are represented at relocation
boundaries. These sources inform the ownership and recovery requirements, not
an assertion that VJ implements their exact mechanisms:
https://v8.dev/blog/maglev
https://llvm.org/docs/Statepoints.html

## Alternatives

1. Lower the existing optimized threshold. This keeps current ownership but
   cannot add the checked inlining absent from the ordinary JIT; an earlier
   threshold change also needs matched evidence and does not prove this cause.
2. Recompile each hot function with verified local inlining while preserving its
   existing frame and cursor contract. This is potentially cheaper, but the
   current region inliner changes checked value and control-flow tables. Its
   frame layout, child bindings, GC roots, and exact fallback state would need
   explicit per-function mapping and authentication.
3. Privately derive and re-admit a complete optimized checked generation from
   the existing logical package, publish it asynchronously, and use it only for
   newly admitted activations. Existing activations remain on the old generation
   to completion. This reuses the established AOT transformation, but changes
   publication, memory and frame ownership; it is an architecture decision and
   its cost and correctness are not yet proven.

The candidate to evaluate is option 3, limited to new activations. Do not migrate
live frames or insert a permanent parallel runtime. If it cannot preserve one
scheduler, value/GC, host-effect and cancellation contract with bounded memory,
reject it and investigate option 2 instead.

## Existing ownership constraint

This is not a dispatch-pointer-only change. `ComponentJobRuntime` constructs
its heap, task store, environment store, host executor, operations and scheduler
against one `CheckedComponentProgram`. `ComponentJobScheduler::State` likewise
retains that exact program, while `ComponentJobFrames::bind_execution_impl`
rejects a different program or tiers owner for an existing job. Module state,
prepared closures and environments also validate their program owner. A derived
component cannot simply be supplied to a new request on the existing scheduler:
the admission and all affected shared owners must first prove compatible logical
identities, shape layouts, captures and references. Rebuilding a second scheduler
or heap would violate the single-runtime requirement and is not an acceptable
shortcut. If compatibility cannot be proven, preserve the current owner and
evaluate a per-function optimization instead.

The public HTTP admission boundary must be checked as well: a long-lived callable
and prepared closure can refer to the original component. An already prepared
callable must never silently acquire a derived function row or layout. Reusable
jobs and per-program native eligibility caches must either be invalidated on
generation changes or remain keyed to their original authenticated owner.
`ComponentRuntimeGenerationOwner` is not this publication boundary: its lease
owns a complete `ComponentJobRuntime`, including its heap and scheduler. Using
it for tier promotion would create independently owned runtime state and violate
the single-runtime contract. Its existing generation tests are useful lifetime
evidence but do not validate checked-code generation admission.

The current function-binding check is a necessary, conservative filter only.
It compares physical function rows, authenticated owners, signatures,
completion types, asynchronous flags and entry/initializer routing. Closure
authority is an atomic fact that can grow as deferred callers are admitted;
matching a snapshot of that fact is not a permanent publication certificate.
An ARM64 component suite verified the same-owner acceptance and foreign-owner
rejection controls in `aarch64-linux-optimized-bindings-20261102-local`.
The same suite also compared an actual baseline and optimized generation for
the numeric-leaf fixture in `aarch64-linux-optimized-bindings-pair-20261102-local`.
That test does not demonstrate cross-generation publication or a speedup.
Final admission must synchronize with the relevant publication and retirement
boundaries or use an immutable authenticated snapshot. Equal type layouts also
do not make shape-owner pointers interchangeable: frame, module and environment
operations currently require the original shape/program owners. Closure values
retain a site index into their original program, while optimization can change
instruction and site placement. A candidate must therefore prove a stable
closure-site mapping and shared value authority or keep those activations on the
original owner. Do not relax pointer checks solely because encoded layouts match.

The global-binding filter additionally requires the same physical row count,
authenticated declaration identity and role for every row, and the same type
identity at each slot. Missing global identities are rejected for nonempty
storage. This is also only a necessary filter: it does not prove the existing
module's initialized state, package routes, native operation proofs, or the
right to pass a differently owned frame into that module. Those remain bound
to the original program and value-layout owner until a runtime admission
certificate explicitly covers them.

The first ownership step is to let private optimized derivation retain the
original immutable value-layout owner. Component freeze must first build and
admit the candidate's own layouts with its requested word limit, then compare
the entire encoded type graph and every layout and root-traversal field before
installing the shared owner. A mismatch or encoding failure rejects the
candidate; the original component and its execution remain untouched. The
shared owner is retained by both components, so neither can outlive its graph.
This step changes no scheduler or execution admission and does not authorize
cross-program frames, globals or closures. The normal source and AOT freeze
paths keep their existing behavior. Verify pointer identity after successful
derivation and reject a foreign graph; test both architectures independently.
The ARM64 and x86 component suites independently passed the shared-owner
derivation, pointer identity, numeric result and existing foreign-layout
rejection controls; this is not a cross-generation scheduling or publication
test.

Admission must also cover the runtime's concrete per-generation dependencies:
`ComponentJobScheduler::submit_root_impl` currently selects the program before
allocating the root frame and passes a program-specific tiers owner;
`ComponentJobFrames` pins that exact program and body; its native eligibility
and handoff caches are currently attached to the scheduler's program. Sharing
the scheduler therefore requires caches keyed and retained by the exact checked
generation, not clearing one cache while old frames remain live. In addition,
the scheduler's reusable job pool retains references to these caches, so a
reused job must be drawn from the matching generation's pool or be completely
rebound after the prior job has retired; changing only the root frame is unsafe.
For the scheduler migration, group its native eligibility cache, native
handoff cache and bounded reusable-job pool in an owner that retains the exact
checked component. Each admitted slot retains the owner used for that job and
returns a reusable job only to that same owner after all frames retire. Until
the rest of admission is implemented there is exactly one such owner and all
root and child jobs use it, so product selection remains unchanged. Failed
admission and cancellation must release the slot's owner without recycling a
live frame; cache allocation and pool bounds retain the existing failure and
memory limits. Verify scheduler, child, reuse, OOM and cancellation regressions
on both target architectures before adding generation switching.
The prior child-construction path made fresh native caches even though the
scheduler could recycle that child into its general pool. Attached children now
inherit their parent's cache owners. At retirement the scheduler checks the
job's program and both cache identities against the retained pool owner; a
foreign or independently constructed job is destroyed rather than recycled.
This prevents both old-generation and external-parent cache contamination.
`ComponentJobOperations` validates instructions and plans against its own
program, and `ComponentHostExecutor` resolves checked host bindings against
its program. The optimized job must carry matching operation and host-binding
proofs while sharing the same heap, reference owner, task store, roots and host
effects. Reusing the original operation table merely because the shape owner
matches is invalid. Publication is still prohibited until these ownership
boundaries and cancellation/shutdown are implemented and tested together.

The host executor has one mutable service owner: database, timer, filesystem,
process and HTTP state must remain there. Its `string_operations_` and
`direct_operations_` tables, however, are indexed by the original program's
function and instruction offsets. The optimization may change those offsets.
Move these index tables into program-owned immutable binding metadata, retaining
the corresponding checked program for their lifetime. Populate each entry only
after matching its authenticated host module, ordinal and exact checked
signature to an implemented binding. Deferred body publication must invalidate
or replace only the affected generation's table; a missing or stale table must
use the existing checked validation path. This metadata may reference stable
binding entries but must never own or duplicate the underlying host services.
The first refactor moves the existing table construction into a checked-program
owner while retaining the original program's existing validation behavior. It
does not authorize candidate host bindings: exact signature comparison, deferred
invalidation, and generation-aware dispatch remain required before using the
builder for another program.

The AOT producer first captures authenticated `CheckedStorageUnit`s, links a
canonical program with explicit entry, initializer and module identities, then
materializes complete bodies before calling `republish_optimized`. An ordinary
source component may still contain deferred bodies. Calling
`source()->republish_optimized()` directly on that component is therefore not a
substitute for the complete-unit capture and authenticated link. A background
derivation must establish the same complete-body and logical binding guarantees
without mutating active frame owners, and must measure the extra capture/link
time and peak memory. It must not assume that the current artifact-only routine
is safe to run concurrently with active source and package publication.

## Required invariants and lifecycle

- Input is the authenticated checked program and exact source/package identity;
  background jobs retain its owners and a generation token until they finish.
- Derivation, complete-body materialization and type/layout re-admission occur
  privately. A failed allocation, invalid body, compiler error or retirement
  discards the candidate and leaves baseline/checked execution available.
- Publish one immutable bundle containing the optimized checked owner, its
  matching native catalog and any call-site/layout/root metadata. Publish under
  the existing generation retirement protocol; recheck generation and program
  identity atomically immediately before publication. A stale result never wins.
- A new activation may select the bundle only at a proven admission boundary.
  Existing frames, their cursors, aliases, roots and pending host effects retain
  their original owner. Never run code compiled for one physical layout on a
  frame admitted under another.
- The first value-owner check compares the full checked type-graph encoding
  and every storage/root layout field. It is deliberately conservative: a
  reindexed graph is rejected even if an isomorphism might exist. The graph
  codec bounds each temporary encoding to 64 MiB; allocation or mismatch rejects
  the candidate. This check alone does not authenticate functions, global
  routes, captures or host effects and must not itself enable publication.
- A checked fallback and every deoptimization return to a cursor and frame of
  the same physical generation. Cross-generation direct calls require a proven
  argument/result conversion and root/lifetime contract; until then they use
  the original generation. No in-flight cancellation, exception or shutdown
  may be duplicated, lost or delayed past the existing contract.
- Retain published code and metadata until all activations and background jobs
  of that generation retire. Bound the number and size of optimized bundles;
  failure to admit within the budget keeps the baseline path. Define concurrent
  readers, stale jobs, invalidation and shutdown before implementing.
- Feedback and profiling remain observational. Promotion cannot disable type
  checking, alter package identity, duplicate host operations or rely on an
  environment selector specific to the benchmark.

## Acceptance and migration gates

Before any integration, construct a controlled source/program experiment that
proves which hot calls are eliminated and measures private derivation time,
peak memory and publication pause. Then add regression coverage for concurrent
publication and retirement, old/new active frames, nested calls, GC stress,
async suspension, host effects, cancellation and failure injection. Validate
source/program/AOT response and database parity, invalidation and shutdown on
Linux ARM64 and separate Linux x86 correctness. Re-run the full replacement gate
on each producer before any Node performance comparison. Finally measure fixed
post-edit and public-read workloads, startup, p95, CPU and memory in independent
lanes with multiple rounds and uncertainty. A slower or inconclusive candidate
is not a performance win.

## Capture isolation finding (2026-11-02)

The current `derive_for_shared_runtime` is not yet a private source-lazy
capture: `CheckedStorageUnitCapture::capture` calls
`materialize_all_bodies_for_artifact` when there is no retained storage-unit
catalog. That loop invokes `materialize_deferred_body` on the original
component; its normal path publishes the lowered body into the original owner.
Thus dispatching this helper on a background thread can change the live
component and contend with its compiler and publication machinery. The
catalog-backed branch returns retained units before that loop, but this does
not prove that every source or program input is catalog-backed, nor establish
closure and host admission. The existing matched Blog experiment measures the
current producer and does not exercise background derivation.

Before enabling asynchronous derivation for source-lazy components, implement
and verify an independently owned complete-body capture, or establish an
immutable complete catalog before runtime activation without changing the
ordinary startup contract. The capture must not publish into the live
component; publication and cancellation races, compiler resource limits, and
shutdown must be tested. A conservative rejection of inputs without a proven
immutable capture is a fallback, not completion of source promotion. Measure
capture time, peak memory, and interference on a real workload before choosing
whether the design meets its budget.

A development change now adds a private-CFG capture path for shared-runtime
candidate derivation. For source units without a catalog, it lowers missing
bodies into capture-owned pools rather than calling the component's executable
body publisher. The captured root is reused when constructing its storage
unit. The retained semantic body store is still shared and locked by
`typed_body_for`; this is not a fully isolated compiler transaction and its
contention, cancellation, stack needs, and memory consumption are unmeasured.
The artifact capture path retains its existing behavior. This path is not wired
to production promotion. The ARM64 component suite passed the new lazy-body
nonpublication check; the corresponding x86 component suite also passed. The first
ARM64 test attempt failed because its read-only container lacked a writable
`/tmp`; the successful retry supplied a bounded temporary filesystem. See
`docs/plan/evidence/aarch64-linux-optimized-private-capture-retry-20261102-local/`.

A follow-up regression starts private capture concurrently with ordinary
execution and compares both private captures with the canonical artifact
capture byte for byte. This is a stress control, not proof that every intended
race interleaving occurred. The ARM64 and x86 component suites passed. See
`docs/plan/evidence/aarch64-linux-private-capture-race-20261102-local/` and
`docs/plan/evidence/x86-linux-private-capture-race-20261102-local/`.

The private lowering path previously invoked `lower_deferred_body_result`
directly on its caller, although compiler work requires the component pool's
8 MiB worker stack. A development change dispatches private lowering through
that pool and executes inline when already on any compiler worker, avoiding a
nested synchronous pool wait. If no compiler worker is available, capture
fails rather than running on an unqualified caller stack. The ARM64 component
suite passed, including capture called from a compiler worker; the x86
component suite passed the same controls. See
`docs/plan/evidence/aarch64-linux-private-capture-stack-20261102-local/` and
`docs/plan/evidence/x86-linux-private-capture-stack-20261102-local/`.
The pool drains its queue during destruction and has no per-job cancellation;
production promotion also needs a bounded outstanding-job policy and a shutdown
protocol. Submitting a task to the same pool and synchronously waiting from one
of its workers can deadlock if the pool becomes saturated. An integration must
avoid nested pool waits and must account for compiler work that cannot be
interrupted, even when its result is discarded on cancellation or retirement.

The private capture and optimized derivation now accept a stop token and check
it before capture, between deferred bodies, after each body, and between major
derivation stages. A stopped candidate is discarded; the original component is
not switched. These checks are cooperative: a body lowering, linking,
materialization, optimization or freeze already in progress is not preempted,
and a publisher must still serialize its final stop/retirement check with
publication. The pre-cancelled control passed in the ARM64 component suite; x86 validation
of the later snapshot is running. See
`docs/plan/evidence/aarch64-linux-private-capture-cancel-20261102-local/`.
This does not yet supply the bounded promotion queue or shutdown/drain policy.

The queued private-lowering task also checks its stop token when a compiler
worker dequeues it, so a cancellation while waiting need not start that body.
An already running lowerer remains non-preemptible. The ARM64 and x86 component
suites passed with this source change; the later controlled queued-cancellation
case is documented below. Direct observation that lowering never starts remains
required before relying on the dequeue check. Evidence is in
`docs/plan/evidence/aarch64-linux-private-capture-queue-cancel-20261102-local/`
and `docs/plan/evidence/x86-linux-private-capture-queue-cancel-20261102-local/`.

A further component control occupies every available compiler worker before
starting concurrent private captures. It uses a deadline so a nested pool wait
cannot leave the test running indefinitely. ARM64 and x86 validation of this
control passed independently on ARM64 and x86. See
`docs/plan/evidence/aarch64-linux-private-capture-saturation-20261102-local/`
and `docs/plan/evidence/x86-linux-private-capture-saturation-20261102-local/`.
It addresses pool saturation, not the separate queued-cancellation interleaving.

Shared-runtime derivation now rejects a candidate before returning it if its
physical function or global bindings fail the existing exact-binding filters.
This is an early failure boundary only: closure authority can change, and a
future publisher must revalidate all applicable owners and retirement state at
admission. This development change is not in the currently running snapshots
and still requires target-specific validation before use.

The ARM64 component suite now passes a controlled queued-cancellation case:
all compiler workers are held, the capture job is observed in the queue, stop
is requested, and the workers are released. Capture reports cancellation and
leaves the original executable-body owners unchanged. This control does not
independently observe whether the lowerer ran. Evidence:
`docs/plan/evidence/aarch64-linux-private-capture-queued-proof-20261102-local/`.
The same controlled interleaving passed on x86; see
`docs/plan/evidence/x86-linux-private-capture-queued-proof-20261102-local/`.

The first ARM64 candidate-binding component run failed in the existing
`pending_baseline_does_not_consume_hot_tier_attempt` control: it asserted that
no hot code was published after releasing the baseline, although the tier owner
is allowed to drain and publish pending work immediately. The test now checks
nonpublication while the baseline is still deliberately blocked, then retains
the existing post-release publication assertion. This corrects the test's
ordering assumption; it does not classify the product candidate as passing.
The failed log remains at
`docs/plan/evidence/aarch64-linux-private-capture-binding-20261102-local/retry.stderr`.
The corrected-test component suites passed independently on ARM64 and x86.
See `docs/plan/evidence/aarch64-linux-private-capture-binding-racefix-20261102-local/`
and `docs/plan/evidence/x86-linux-private-capture-binding-racefix-20261102-local/`.

The uncorrected test snapshot passed the x86 component suite, including the
candidate binding checks; this does not repair its timing-sensitive assertion.
The corrected-test snapshot also passed target-specific validation. See
`docs/plan/evidence/x86-linux-private-capture-binding-20261102-local/`.

A development host-boundary check now verifies a candidate against the existing
executor's value authority and implemented direct host bindings. It materializes
candidate function plans, compares source host signature identities, and checks
each call's admitted operand/result shapes against the service binding. Missing
bindings reject the candidate. At this stage indirect callable authority was
conservatively rejected; the later extension below records it for separate
admission. This check owns
no service state and is not connected to publication or dispatch. It is a
point-in-time prerequisite, not a certificate against later invalidation;
closure/function/global ownership, host-effect lifecycle and final publication
remain separate gates. The ARM64 component suite passed a direct clock host
control, a hostless derived candidate, and foreign-layout rejection; the x86
component suite also passed. See
`docs/plan/evidence/aarch64-linux-candidate-host-proof-20261102-local/` and
`docs/plan/evidence/x86-linux-candidate-host-proof-20261102-local/`.

A follow-up control derives a separate optimized component from an authenticated
program containing a clock host call, then checks its host binding against the
original runtime's executor. The ARM64 and x86 component suites passed that check. This covers host-binding
admission, not execution of candidate frames or concurrent publication. See
`docs/plan/evidence/aarch64-linux-candidate-host-crossgen-20261102-local/` and
`docs/plan/evidence/x86-linux-candidate-host-crossgen-20261102-local/`.

The current host-binding check calls `function_plan` for every candidate
function on the host executor's owner thread. It therefore must not be invoked
on a request or scheduler turn as a production promotion step: plan creation
can perform compiler work and cause an unbounded pause. Before integration,
prepare authenticated immutable call-site facts on a compiler worker and
perform only a bounded owner-thread validation against the existing binding
registry, with generation and retirement checked at final publication. The
current method is a correctness probe, not a low-pause publication mechanism.

The development host check is now split: `prepare_candidate_host_bindings`
pins candidate plans and extracts direct host sites without accessing the
host service registry; it can run on a compiler thread and accepts cooperative
cancellation. The runtime owner then validates the bounded immutable proof
against its existing registry and rejects stale plans. The subsequent extension
records indirect authority for separate admission. Each proof caps functions and
host sites at 65,536; these are admission limits, not measured latency or memory
budgets. Plan invalidation can still race after validation, so final generation
publication must recheck under its own synchronization. The split and stale-plan controls passed the ARM64 and x86 component suites.
The separate background-thread preparation control passed on both targets. See
`docs/plan/evidence/aarch64-linux-candidate-host-background-20261102-local/`
and `docs/plan/evidence/x86-linux-candidate-host-background-20261102-local/`.

Native callable payloads identify host ordinals and are validated against the
checked program's host signature catalogue. Before broader indirect-call
admission, shared-runtime derivation now requires identical host signature and
nominal-identity maps in addition to the existing value, function and global
checks. The maps are compared under the already required identical type graph.
This is a necessary early rejection only: dynamic callable ownership, host
registry availability, candidate dispatch and publication still need proof.
The ARM64 and x86 component suites passed matching and mismatching host-
catalogue controls. See
`docs/plan/evidence/aarch64-linux-candidate-host-catalog-20261102-local/` and
`docs/plan/evidence/x86-linux-candidate-host-catalog-20261102-local/`.

The candidate host proof now records native callable literals and indirect call
presence instead of rejecting them outright. Owner-side validation requires
identical host signature and nominal catalogues and authenticates each native
literal's ordinal, module and result shape. The proof explicitly reports that
indirect callable admission is still required: it does not authorize closure
sites, function-valued references, frames, or dynamic dispatch. A generic clock
function-value control and an existing x86 mixed closure/host control were added;
the ARM64 component suite passed the generic clock function-value control.
The x86 component suite also passed the mixed closure/host control. See
`docs/plan/evidence/aarch64-linux-candidate-host-indirect-20261102-local/` and
`docs/plan/evidence/x86-linux-candidate-host-indirect-20261102-local/`.

## Closure identity across candidate generations

`ComponentEnvironmentStore::Closure` stores an index into the original
component's append-only `closure_sites` table. `prepare_closure` resolves that
index in the original owner and retains target-local numbers, type words,
snapshot words and shared-cell handles. Candidate call-site tables are built
independently, and their physical indices and instruction positions may change
after optimization. Therefore, neither equal site counts nor an equal numeric
site index authenticate a closure in another generation. The original closure
must stay rooted in the existing environment store for its full lifetime.

A candidate admission needs to authenticate the logical target function and
signature against both checked owners, pin the candidate target plan, and
compare each capture's target-local storage shape, width and shared-cell mode.
Captured references and cells remain rooted by the original shared heap and
environment; live frames retain their own generation. A missing identity,
changed capture layout, stale plan, invalid cell or unsupported mapping must
remain on the original checked generation. New closures created by candidate
code additionally need an authenticated mapping into the same environment
store; validating old closure values alone is insufficient. The mapping and
publication recheck must be synchronized with invalidation and cancellation.

LLVM's statepoint model requires live GC references to remain correctly
represented across safepoints, and V8's speculative indirect-call optimization
checks the target and deoptimizes on a mismatch. These are relevant design
constraints, not evidence that this VJ mapping is implemented or safe:
https://llvm.org/docs/Statepoints.html
https://v8.dev/blog/wasm-speculative-optimizations

A development point-in-time closure check now resolves a live closure only in
its original environment store, checks the candidate's shared value owner and
logical target identity, pins and checks its current target plan, and validates
capture destination types, widths, cell bindings and stored cell handles. It
rechecks plan currency before returning. It neither roots a new candidate
activation nor authorizes publication or creation of candidate closures. The
first regression exercises an existing zero-capture closure and stale-plan
rejection; the ARM64 and x86 suites passed. A separate shared-cell control
also passed on both targets. The scalar value-snapshot control passed on ARM64
and x86. On ARM64, scalar and string captures in snapshot and shared-cell mode
passed a check after collection with the closure rooted in the original
runtime; the corresponding x86 correctness-only run also passed. These checks do not
establish concurrent GC, cancellation, or cross-generation execution.
See `docs/plan/evidence/aarch64-linux-candidate-closure-snapshot-20261102-local/`
and `docs/plan/evidence/x86-linux-candidate-closure-snapshot-20261102-local/`.
The ARM64 post-collection test evidence is in
`docs/plan/evidence/aarch64-linux-candidate-closure-reference-gc-fix-budget-20261102-local/`
and `docs/plan/evidence/x86-linux-candidate-closure-reference-gc-fix-20261102-local/`.

The closure proof's initial check required a non-shared snapshot capture to
have no shared-cell binding in the target frame. Existing capture installation
only requires a binding for a shared-cell capture; a snapshot may initialize a
local that later acquires shared-cell storage. The development check was aligned
with that existing behavior to avoid rejecting a valid captured value. This
source adjustment was included in the passing scalar snapshot controls above.

A direct-frame ARM64 and x86 control executes an optimized checked candidate using the
original runtime's shape, heap, reference and root authorities. The candidate's
own `ComponentJobOperations` is accepted and the original generation's
operations are rejected; the frame returns the expected scalar. This does not
exercise scheduler admission, host effects,
closure installation, concurrent collection or publication. Evidence:
`docs/plan/evidence/aarch64-linux-candidate-frame-operations-20261102-local/`
and `docs/plan/evidence/x86-linux-candidate-frame-operations-20261102-local/`.

Before a scheduler can switch its active generation, asynchronous child
preparation must pin the parent's pool owner. A child reserved before a switch
must not be assigned the new pool at commit. The scheduler associates a
prepared child with the owner of its scheduler-managed parent; independently
constructed parents have no scheduler pool and their children are discarded on
retirement. Commit checks the pinned program and both cache identities against
the prepared child, and existing rollback releases that pin on failure or
cancellation. This change does not switch the active generation or relax the
current exact-program admission checks. The existing async child, cancellation,
foreign-cache and OOM controls must pass separately on both targets.

Root admission must likewise select and retain one generation before resolving
its function plan or acquiring a reusable job. The same selection supplies the
frame, execution binding, capture installation, result shape and retirement
pool; an admission error rolls back the reserved slot. The current runtime still
selects its original generation, and no publication or fallback behavior changes
until all other owner checks are implemented. Existing root, closure, async,
allocation-failure and cancellation tests cover the unchanged product path.

For a scheduler-managed child, prepare and commit authenticate the parent's
checked program against the pinned parent generation rather than against the
scheduler's original program. External parents retain the existing original
program check. This allows an old in-flight job to keep its own authority after
a future generation switch without authorizing that switch today. Both paths
still require the same reference, Task and root owners, and the child must match
the pinned program and native caches. Rejection remains transactional: the
reservation and prepared child retire through the existing rollback.

The candidate's global-route precheck must also compare module initialization
provenance: presence, root, entry, and the complete initialization graph must
agree in both directions. Equal physical slots alone do not prove that existing
initialized storage belongs to the same package generation. Reject mismatches
before a candidate can be considered for shared-runtime admission; this check
does not itself authorize module-state binding or publication.

The initialization-authority precheck passed the component suite on ARM64 and
x86, including a shared graph positive case and a different-root rejection:
`docs/plan/evidence/aarch64-linux-module-init-generation-20261102-local/` and
`docs/plan/evidence/x86-linux-module-init-generation-20261102-local/`. These
checks do not bind a candidate frame to the existing module or prove that a
concurrent generation publication is safe.

A module compatibility proof is tied to the original checked owner and the
candidate, retains both, and checks the exact shared shape authority, global
bindings, initialization graph, and function identities. Preparation may run
on a compiler worker. The module owner rechecks compatibility on its execution
thread before accepting the proof; missing, stale, foreign, or mismatched proofs
are rejected. Binding must never create or reinitialize module storage. This
is a point-in-time admission only: before production promotion, final publication
must synchronize invalidation and replace repeated admission scans with a
bounded authenticated immutable certificate. Tests must exercise preserved
initialized globals and reject a foreign module and incompatible candidate.
The proof weakly identifies the exact module-state instance; matching checked
programs and reference domains alone do not authorize a different store. It
must not retain that thread-owned state on a compiler worker: validation locks
the weak reference on the owner thread and rejects an expired store.

A candidate-created closure cannot use its numeric closure-site index in the
original environment store. Its authenticated mapping must select an original
site with the same target function identity and signature and the same ordered
capture destinations, types, modes, payload offsets and widths. Source locals
are read from the candidate frame and need not have the same numbers. The
original site remains responsible for storage and GC traversal. An absent or
ambiguous non-equivalent mapping must reject promotion; it must never reinterpret
an index. Because original sites can be lazily appended, preparation must either
pin an immutable site snapshot with publication validation or complete and
freeze the relevant site catalog off the runtime thread. Capture, invalidation,
cancellation and bounds must be checked before publication. Existing closure
values still require separate target-plan checks and remain rooted in the same
store; mapping creation sites alone does not authorize their dispatch.

A development creation-site map now materializes the checked site catalogs off
the runtime thread and pins each candidate caller plan. It matches target
identity, target row, signature and the full ordered storage-side capture layout,
while allowing source-local numbers to differ. It caps each catalog at 65,536
sites and the mapping work at 1,048,576 comparisons, checks cancellation during
the scan, and rejects missing matches. Matching equivalent original sites is
safe because the original store uses the same target and capture storage layout.
The map alone does not publish a generation or prove closure dispatch;
plan invalidation and cancellation during catalog materialization still require
publication-level handling. The caps reject optimization and preserve the checked
fallback, not language functionality.

Candidate frames can now bind the original environment only with a current map
for their exact checked owner. Closure creation uses the candidate plan to read
source locals and the mapped original site to publish into the existing store;
attached async children retain the same map. The old checked path keeps its
existing exact-owner binding. A direct scalar-capture creation test is under
validation on both targets. This change does not yet authorize scheduler
publication: existing-closure dispatch, atomic invalidation and cancellation,
reference/shared captures during execution and fallback still require proof.

The current experimental environment binding checks `ClosureMap::current()`
on each bind, including an attached child. Consequently it can reject a child
of an existing candidate activation after a plan invalidation. It is not yet a
valid implementation of the approved requirement that in-flight activations
continue on their old generation. Candidate promotion must remain disabled until
a generation retains the relevant plans for its entire activation tree and
child admission uses that retained generation; a snapshot recheck alone cannot
supply this lifetime guarantee.

The activation-tree gap is broader than environment binding: indirect target
selection and `bind_execution_impl` consult the program's current function plan.
An invalidation between parent admission and child creation can therefore select
a new plan, or mismatch the closure map, even when the parent remains pinned.
A publishable generation must retain a consistent function-plan set and use it
for root, direct, indirect and asynchronous descendants as well as per-generation
native eligibility. Publication and invalidation must be synchronized, and old
plan sets must remain alive until all dependent activations, tasks and callbacks
retire. Failure to prepare or revalidate a complete set leaves new calls on the
original checked generation. The existing experimental candidate frame path is
not a substitute for this activation-tree guarantee.

The experimental closure map now retains the candidate's complete function
plan set. A candidate indirect call selects and enters its pinned target plan
instead of the program's current plan, so an already bound direct-frame
activation can retain its target after invalidation. Map admission rejects any
plan that is already stale. The component regression invalidates the target
after closure creation and collection, then invokes it from the existing
candidate frame. This change is under validation. Direct calls, asynchronous
descendants, native admission and atomic publication still require the same
generation lifetime treatment before ordinary promotion can be enabled.

An ARM64 invalidation control exposed a second boundary in synchronous child
entry: capture installation used the retained plan after the first fix, but the
child execution cursor did not retain that plan and reloaded the current one on
its first advance. Child publication now installs the exact admitted plan and
body together. A frame, capture layout and execution cursor must refer to the
same immutable plan until retirement. The regression intentionally invalidates
the current target before child entry. This is still separate from direct and
asynchronous generation selection and does not itself authorize publication.

For direct synchronous calls of an already admitted candidate activation,
scheduler selection and the checked frame entry must use the same retained
target plan as the activation's generation, including its frame and body. A
native direct-call proof remains usable only while its own current-plan checks
pass; otherwise checked entry uses the retained generation plan. Original
jobs continue to use their existing plan lookup. Missing or inconsistent pinned
plans reject the candidate call; no selection of a new body is permitted for an
old activation. Atomic generation publication and async paths remain separate
requirements.

For async candidate descendants, the original activation must retain the same
candidate plan set through target selection, child frame construction, capture
installation, producer publication and child environment binding. A new root
must reject a stale plan set, while a child of an already admitted activation
must inherit its parent's exact environment and plan owner without requiring the
set to still be current. That inheritance must be an internal operation tied to
the live parent, not a public way to bypass admission. Cancellation, failed
producer publication, GC roots and shutdown retain their existing owners; any
failure must roll back the reserved child and pending Task. Both fused and queued
async paths need tests that invalidate a target after the parent starts.

A queued async child may originate from an already bound candidate frame even
when the scheduler retains the original runtime program. Its parent must have
an authenticated map from that exact original program to its exact candidate,
and the same scheduler-owned environment, roots, references and Task store.
The existing public reservation remains transactional. A parent outside the
scheduler has no scheduler pool owner, so its child is discarded on retirement;
this does not publish the candidate for root submissions. The queued test must
invalidate the child target after parent admission, then prepare, commit and
cancel the child using the original scheduler and Task store.
This queued admission is not enabled: the environment mapping alone does not
certify the candidate's host-effect dispatch, so accepting it through the public
scheduler reservation before the complete generation certificate would be unsafe.

The host executor's existing direct-operation cache is indexed by the original
program's function and instruction positions. `complete_job_effect` currently
accepts a pinned plan with the shared value authority and then uses those
positions to select that original cache. A candidate may rearrange instructions,
so a valid candidate host-site proof alone does not make that lookup safe. Before
candidate effects are admitted, dispatch must select a table authenticated to
the exact retained candidate plan and instruction, or use an equivalently checked
binding lookup. The table must retain its plan set for the activation lifetime
and use the existing executor's service state. Original-program dispatch must
retain its existing pinned-plan behavior across invalidation. Missing or stale
candidate authority must reject admission before any host effect; a separate
service executor is not a valid substitute. This is a source inspection finding,
not a demonstrated failure on the ordinary product path, where candidate
publication remains disabled.

The existing direct-operation cache now retains the host identity alongside
each binding. A cache hit is usable only when that identity equals the active
instruction's module and ordinal; otherwise dispatch resolves the active host
identity through the executor's binding directory. Both paths validate the
active body's operand and result shapes against the selected binding before
performing an effect. This hardens dispatch even if instruction positions move;
it does not authenticate a candidate generation, prove atomic publication, or
enable candidate scheduler admission. The added validation has an unmeasured
runtime cost. The ARM64 and x86 component-suite acquisitions for this change
passed under the target-specific evidence directories
`aarch64-linux-host-cache-identity-20261102-local` and
`x86-linux-host-cache-identity-20261102-local`.

Host and closure proofs are built independently and must refer to the same
candidate and immutable plan for every function. A host proof now exposes a
bounded identity comparison against the closure map. That check alone does not
claim currentness, owner-side host verification, or publication authority.
The regression prepares both proofs, invalidates one target and checks that a
new host proof cannot be combined with the old map while the retained old proof
still names the old plan set. This change has not yet been validated by a
component-suite acquisition. An owner-side combined verification now also
rejects a foreign original executor, a mismatched plan set, and a stale map
before checking the candidate host bindings. This remains a point-in-time
check: invalidation can still race after it returns, so the result must not be
used as publication authority. Combined-verification tests are not yet run.

The publication synchronization boundary must cover all plan retirement
owners, not only `invalidate_function_plan_if_body_shape_mismatch`:
`ensure_function_plan` may retire a plan after rechecking its body, and
deferred body publication may also clear a stale plan. Their existing per-plan
mutexes and builder waits make lock ordering relevant. Publication must
coordinate with every retirement and body-publication path without holding a
new lock across a builder or reentrant materialization. Until that boundary is
implemented and tested, the combined snapshot check cannot admit optimized roots.

For a publication lease, plan retirement and the final deferred-body commit
must take a per-component publication mutex only around their actual mutation.
The lock order is existing plan/index/body locks first, publication mutex last;
publishers holding the publication mutex may only read atomic plan identities
and commit a prepared pointer, and may not call builders, materializers, or
owner verifiers. Acquiring the two component locks uses deadlock-avoiding
multi-lock acquisition. A lease retains both component owners and fails if the
map is already stale. Active frames retain their earlier plans; the lease does
not authorize a generation or bind runtime state. Tests must show that plan
retirement cannot cross the lease, stale maps fail admission, and both owners'
retirement paths are covered. Shutdown, host/module proof authentication and
scheduler publication remain separate requirements.
The component now takes this mutex in the three identified retirement paths
and the deferred-body commit; `PlanPublicationLease` locks both components and
rejects a stale map. The new controls passed the ARM64 and x86 component suites.
This has not yet been integrated into a scheduler commit or shown to cover
shutdown and cancellation races.
The lease is thread-affine because its mutex ownership cannot move between
threads. Destruction on a different thread terminates before either mutex is
unlocked; ordinary acquisition and release remain on the scheduler owner thread.
The ARM64 and x86 component suites pass with this follow-up. The suite
does not exercise destruction on a foreign thread.

Root callable admission is another generation boundary. `prepare_callable`
and both `submit_callable` variants currently resolve target plans through the
scheduler's original program, while `submit_root_impl` pins `job_generation`.
Changing only `job_generation` would combine the original callable decision
with a candidate frame. A complete commit must pin one generation before
resolving the target and use its retained target plan through capture
installation and submission. The original environment still authenticates
the callable and captured values; the candidate closure map must prove the
correspondence. A stale prepared callable must be revalidated or rejected
before effects. Existing original jobs retain their existing generation.
Callable target resolution now selects the scheduler's pinned generation, and
submission receives that same generation explicitly. Reference and closure
identity checks continue to use the original environment. Candidate capture
mapping, candidate operations/tiers, stale prepared-callable proof and actual
generation publication remain unimplemented; the current-generation change
passed the ARM64 and x86 component suites.

Root admission also needs a single plan identity. The scheduler currently
selects a root plan, allocates its frame, and publishes arguments before
`bind_execution_impl` selects a plan again. Its retargeting check compares
value count and total storage size, but those checks do not establish that
the argument ranges are identical. A publication between the two selections
could therefore reinterpret already published arguments. The scheduler should
pass the exact retained plan used for frame allocation to its internal binding
operation; old roots retain that plan even if publication changes, and new
roots choose the newly admitted plan. No public caller may supply an arbitrary
plan as authority. Failed admission must release the reserved slot and its
scope as it does today. A regression must force invalidation between allocation
and binding, verify arguments and result, and exercise cancellation and
retirement. This is an inspection finding; no ordinary-path failure has been
demonstrated. Scheduler root admission now passes its retained frame plan to
the private execution binder, which rejects a different frame and does not
retarget an argument-bearing root. Other binding paths are unchanged. This
change passed the ARM64 and x86 component suites but is not yet covered by a
deterministic invalidation-at-admission regression. A subsequent test submits,
completes and cancels parameterized roots while another thread invalidates the
published plan. This stress control does not guarantee an invalidation at the
precise allocation-to-binding boundary; a deterministic interleaving still
requires independent validation. The ARM64 component suite containing this
stress control passed; x86 correctness validation remains in progress.

For a future candidate root, the scheduler's exact already-populated frame plan
and the candidate closure map must name the same function plan. The private
frame binder now accepts both authorities only when their identities match; it
does not retarget the root frame. The map's identity check intentionally does
not establish currentness: live frames retain their pinned plans after
invalidation, while a publisher must separately hold the publication lease.
The component regression covers exact, foreign, missing and retained stale
plan identities. Its acquisition is in progress. Scheduler candidate admission,
publication, deterministic root-binding interleavings and product gates remain
unimplemented or unverified; this does not enable optimized publication.

Candidate-root admission must linearize before any argument, task or effect is
published. At that point the scheduler must acquire the plan publication lease,
authenticate the selected candidate and create a one-use, owner-thread-only
admission authority retaining its exact generation and plans. If the map is
already stale, admission selects the original generation. Once admitted, the
root is an old-generation activation for invalidation purposes and may finish
binding its retained plans after the lease is released. The authority must not
be reusable for a later root, and a failed admission must retire any reserved
slot and unpublished Task before fallback. The existing environment binding's
`current()` check cannot by itself implement this: invalidation may occur
between that check and binding, or between publication and the next request.
The scheduler now creates a noncopyable, single-use root admission while the
lease is held, falls back to its original generation if the lease cannot be
acquired, and passes the retained candidate owners into root binding. This
path is not yet reachable from a published candidate. The updated component
acquisition is running; it does not exercise a candidate scheduler publication
or prove the deterministic invalidation interleaving. No candidate generation
may be installed until those cases and shutdown are verified.

The closure map previously tracked every candidate function plan but only
original functions that created closures. That was insufficient authority
for a whole-program candidate: changing an unrelated original function could
leave the map apparently current. It now retains and rechecks all original
function plans. An opaque derived-candidate record also retains the original
plan set observed before checked derivation; a future publisher must require
that record to match the map, then acquire the map's publication lease before
installing the candidate. This rejects arbitrary same-layout programs and a
source-plan replacement during derivation. It relies on retained plan identity
to prevent address reuse. The source registry's captured body identity must
still be authenticated against those plans, including deferred-body commit;
stable plans alone do not establish that property. Neither the new record nor
its checks are connected to publication yet. The no-closure-caller
invalidation regression is pending.

The currentness check additionally compares each retained plan's body owner
with its component's atomically published certificate body. This read is safe
inside the short publication lease and rejects a deferred-body commit that has
not yet retired a prior plan. It does not by itself prove that the capture's
relocated private bodies correspond to those certificate bodies; the capture
owner must still provide that proof. This additional check has not been tested.

Current candidate admission would scan all retained plan/body identities for
every root. Before enabling it, measure that cost on the real service workload.
If it is material, a bounded monotonic component publication revision may
replace repeated scans only after every invalidation and body commit advances
the revision under the publication mutex, initial map creation authenticates
the complete plan set under the same mutexes, and wraparound fails closed.
Plan construction, concurrent retirement and both component identities need
explicit interleaving tests; a sampled or unsynchronized revision is not proof.

Capture provenance must be owned by the same source-body publication that
relocates a private compiler result. For a deferred body, the publication must
retain the exact immutable private body and its literal/capture resource owners
alongside the resulting published body and logical function identity. Reuse by
another component must reuse that record, rather than asserting that a new
private lowering happens to be equivalent. The capture checks that the leaf
job selected for each logical function is the retained private origin and that
the corresponding original component plan is bound to the published result.
Linked functions use their checked package identity and local function row,
not a physical row shared across packages. An immutable artifact catalog needs
its own exact catalog and function-owner proof; an eager source body needs an
immutable source snapshot proof. Missing or foreign provenance rejects the
candidate and leaves the original generation running. Proof construction must
not hold a source publication mutex across compiler jobs or scheduler work.
Cancellation and allocation failure must retire partial provenance and leave
the existing body publication usable. Tests must cover direct source, linked
and artifact ownership, resource relocation, reuse, competing publication,
cancellation and a same-shaped foreign body. The extra retained body/resource
memory and capture CPU cost require measurement before enabling promotion.
The source-body publication transaction now retains the exact private body and
its resource owners before relocation, in an immutable origin record. Only
the component publisher can attach that record; ordinary externally supplied
body publication does not create it. The component certificate additionally
retains the exact source snapshot from which its own body was admitted.
Candidate preparation now checks that snapshot and, for deferred source bodies,
checks the corresponding leaf compiler job against the published origin. A
regression checks same-job identity and rejects copied foreign bodies and source
snapshots. These changes are unverified. Catalog ownership, concurrent body
publication, admission interleavings and publication authority remain open.
The retained memory and allocation behavior remain unmeasured.

An eager source snapshot and component certificate currently retain separate
body copies. Reusing the source snapshot directly is not yet safe:
`CheckedFunctionTables::view()` mutates its derived cleanup-region vector, so
sharing that object across component owners could create a data race. Keep the
copies until cleanup metadata has an immutable publication contract and a
concurrent regression; charge and measure their cost in the candidate budget.

An owner-thread candidate commit is now implemented in the runtime and
scheduler, but ordinary feedback does not call it yet. The runtime checks the
derivation, host and module authorities and constructs candidate-specific tier
and operation owners. The scheduler permits one live candidate, acquires the
plan lease, rechecks the derivation and swaps its admission owner; existing jobs
keep their retained generation. A stale map selects the original generation
before callable resolution and root publication. An ordinary scheduler
regression is being added for old, candidate and fallback roots. This path is
not qualified until that regression, source/package provenance, cancellation,
shutdown, both target suites and product gates pass. Feedback-driven background
construction and publication are still not implemented.

Whole-program construction must run only after checked execution feedback has
crossed the existing optimized threshold. Each runtime may have at most one
candidate task or retained candidate; the compiler task retains the original
checked program, source generation, cancellation token and immutable results,
not the runtime or host. The owner thread may poll a completed task only at an
idle scheduler/pump boundary, authenticate host/module state, and commit through
the scheduler lease. Failure, cancellation, stale source, resource limits and
shutdown leave the original generation available. Shutdown requests stop and
joins the task before releasing any original owner; it must never wait while
holding a plan, source-publication, scheduler or host lock. Candidate derivation
may demand lazy plans on a compiler worker. Such a worker must execute nested
lowering on its existing compiler stack rather than submit to the same full
pool and wait. A saturated-pool regression covers this boundary. The task,
feedback trigger, product polling and shutdown path have not been wired yet.

The existing optimized threshold sets a durable non-AOT hot-feedback bit on
its checked tier owner; retirement makes the bit ineligible. Whole-program
plan and call-site preparation check cancellation between functions. The
runtime now has an explicit hot-feedback-gated compiler task, nonblocking
owner-thread poll and commit, and stop/join before session close or runtime
destruction. The compiler task retains the checked program and only a weak
module reference. These changes and their lifecycle regressions are unverified.
Ordinary execution does not start this task until a byte-accounted candidate
allocation budget and its shutdown/interleaving checks are complete. The input
wire limit alone does not provide that budget.

The previous runtime permitted only one successfully submitted candidate
attempt over its lifetime. This prevented a durable hot-feedback bit from
creating a compiler storm on deterministic rejection, but also prevented
retry after invalidation. The worktree now has the unverified epoch-based
invalidation retry described below; retry after transient pressure is still
not implemented and automatic promotion is not enabled.

The existing codec byte limit is per storage unit; it does not bound the sum
of units, decoded tables, inlining growth, temporary copies or the retained
candidate. A post-build size check would therefore allow the allocation spike
it is meant to prevent. The candidate's acquisition budget must be charged
before allocations across capture, link, rewrite and candidate publication,
including temporary high-water usage and retained memory. Existing program,
heap and active-generation allocations are not charged to this separate
budget. Exhaustion is a retryable optimization failure, not a product failure;
partial candidate objects and their charges must retire before another attempt.
The budget must propagate through nested compiler work and remain valid through
shutdown without using a process-wide memory limit. No implementation or
measured safe budget currently exists.
One task per runtime is not a process-wide bound: multiple runtime domains can
exist concurrently. A process-wide single-candidate compiler
permit now remains owned until a completed result is consumed or a cancelled
task is joined. A busy permit rejects optional work without changing that
domain's checked execution; a regression checks admission and release between
two runtimes. The ARM64 component suite passed this check in the
[admission acquisition](../plan/evidence/aarch64-linux-candidate-work-admission-20261102-local/role-candidate-work-admission-retirement.json);
x86 verification of that snapshot is still running. This limits concurrent candidate work, not retained published
generations or their bytes. Full cross-domain allocation accounting remains
unimplemented, and no value, GC or execution state is shared by the permit.

As an initial input constraint, candidate capture now accounts encoded unit
bytes across the complete package rather than applying the codec limit to each
unit independently. The candidate preparation limit is 64 MiB; exceeding it
rejects only optional promotion. This limit does not cover the allocations
needed to construct the units, encoding scratch, optimizer growth or retained
runtime memory, so it is not a peak-memory budget and does not authorize
automatic promotion. The value and its overhead have not been measured;
single-unit and multi-unit correctness checks passed on the
[ARM64](../plan/evidence/aarch64-linux-candidate-wire-bound-20261102-local/role-candidate-wire-bound-retirement.json)
and [x86](../plan/evidence/x86-linux-candidate-wire-bound-20261102-local/role-x86-candidate-wire-bound-retirement.json)
snapshots. Later ownership changes have separate evidence.

### Remaining wire budget before encoding

Capture previously encoded a complete unit using the independent per-unit
codec limit and only then compared its size with the remaining aggregate
allowance. For finite candidate limits, pass the smaller remaining allowance
to the table, type and complete-unit encoders before producing their wire
buffers; fail optional promotion if even the unit header cannot fit. Preserve
the unlimited ordinary artifact path and the checked original on failure.
The budget counts serialized lengths, not actual allocator consumption:
vectors may reserve more than their length and multiple buffers, table copies,
admission scratch and retained candidates overlap. Rust's [Vec capacity
documentation](https://doc.rust-lang.org/stable/std/vec/struct.Vec.html)
similarly distinguishes logical length from allocated capacity. Validate
single and multi-unit boundaries, exact-fit acceptance, ordinary uncapped
capture and fallback on both isolated Linux targets. This is one resource
boundary, not a substitute for the outstanding allocation-accounted budget.

For a single source owner, the root table snapshot is consumed exactly once:
the root identity and asynchronous-target map are completed before unit
construction, and no code may read the root snapshot after that construction
begins. Move that private snapshot into construction instead of copying it a
second time. Linked multi-owner capture retains its independent leaf snapshots.
Failure or cancellation discards the private tables and cannot change the
source or component owners. Verify both capture routes, identity and fallback
on both targets; the actual peak-memory effect is unknown until measured.

Unit creation still serializes and decodes its tables because decoding seals
the canonical transport representation. For a private rvalue table owner,
the encoder finishes reading the table before the decoder begins; release the
private input at that boundary and decode the retained wire as before. Borrowed
table callers continue to retain their inputs. Unit identity, canonical decode,
admission, references, failures and ordinary artifact behavior remain unchanged.
The source owner is never moved. Compare owned and borrowed canonical bytes and
failure behavior on both targets, then measure allocation peaks. This removes
one overlap but does not bound allocator overhead or the remaining allocations.

For a linked multi-owner source with an authenticated linked program, capture
needs only the root function count and asynchronous flags to construct the
logical target map. Read those fields under the existing source publication
view and copy the small flag vector; do not clone all linked tables. Release
the view before leaf lowering, callbacks, or candidate construction. The
anonymous/no-linked-program fallback still needs the complete root wire to
derive its package identity and therefore retains the existing snapshot path.
An allocation failure or cancellation releases the view and leaves source
publication unchanged. Validate linked identities, asynchronous references,
concurrent publication and both target suites before measuring the effect.

The temporary component frozen around a newly linked candidate is used only
to complete and validate body materialization. Its synchronous materialization
loop must finish before the component and its compiler workers are released;
the linked source and its authenticated units remain owned independently.
Release this temporary component before source republishing starts, and keep
all existing admissions and final generation proofs. Cancellation or failure
continues to discard only the candidate and leaves the original executable.
Verify candidate publication, concurrent cancellation and source/artifact
lanes on both targets. This shortens an overlap; it is not a measured or
comprehensive peak-memory limit.

### Cooperative cancellation inside optimization

The runtime owns the cancellation request and joins the compiler task before
releasing its owners. Candidate republishing must pass that request through to
the forwarding, leaf and region rewrite loops. A cancelled rewrite may leave
its private tables partially changed, but those tables must be discarded and
must never be admitted or published; the original checked generation remains
the execution and fallback owner. Existing synchronous publication calls keep
their no-cancellation behavior. Poll at function and rewrite-round boundaries
without holding runtime publication locks. Cancellation does not currently
interrupt a single admission, link, allocation or rewrite operation, so this
change alone cannot establish a shutdown latency bound. Validate cancellation
inside each rewrite and the original generation after rejection on both
isolated Linux targets before using this path automatically. This follows the
[.NET cooperative cancellation model](https://learn.microsoft.com/en-us/dotnet/standard/threading/cancellation-in-managed-threads):
the listener, rather than a forced thread termination, observes the request.
The request predicate is monotonic: once true it remains true throughout the
operation. This is true for the runtime's stop token and ensures that a
cancelled partial rewrite cannot be mistaken for a completed pass.

### Retry after checked-generation changes (implementation under verification)

HotSpot can return to a lower tier on invalidation and reprofile, while its
compiler distinguishes retryable failures from methods that should not be
compiled again; see [tiered transitions](https://cr.openjdk.org/~coleenp/2019/8233913.01/webrev/src/hotspot/share/compiler/tieredThresholdPolicy.cpp.sdiff.html)
and [compiler failure handling](https://cr.openjdk.org/~egahlin/8199712.1/src/hotspot/share/compiler/compileBroker.cpp.html).
VJ's former permanent per-runtime one-attempt latch could not perform that recovery.
The worktree now records a monotonic component mutation epoch covering each
function-plan publication or invalidation and deferred body publication. The
epoch is a retry hint only, never authority for publication: the existing
plan/body identities and generation lease remain the authority. Acquire an
epoch before submitting a task; a later distinct epoch may permit another
attempt after the prior work is joined and the candidate slot is free. If
the epoch saturates, suppress further retries rather than wrap and confuse
two generations. The initial demand materialization can itself change the
epoch, so one additional attempt may be admitted after demand materialization;
unchanged fully materialized generations do not retry. Transient resource failures require a typed
classification and bounded backoff, not error-string matching. Shutdown
permanently disables scheduling; the global candidate permit remains held
until retirement; failure always leaves the original checked generation
available. Validate concurrent mutation during preparation, invalidation after
publication, deterministic failure, temporary capacity pressure, saturation,
and active old roots on both targets. The epoch and changed-generation retry
were verified for generation changes on ARM64; x86 verification is running.
Typed transient-failure classification and backoff are implemented in the
worktree, with the isolated policy tested on both Linux targets. Runtime-level
OOM handling, automatic polling and allocation-accounted peak memory remain
unverified or open.

For transient `std::bad_alloc`, the candidate owner will allow at most two
submitted or allocation-failed attempts for a given mutation epoch, separated
by at least one second on the monotonic clock. This delay also applies if the
epoch changes while memory remains under pressure. A compiler permit that is busy
is capacity contention rather than an allocation failure and does not consume
an attempt. Other failures remain suppressed until the epoch changes; epoch
saturation remains fail-closed. No sleeping or compilation occurs on the
owner thread, and an allocation failure cannot alter the checked execution
owner. Stop still joins the task before releasing its permit. This bounded
retry does not constitute a peak-memory budget or enable automatic promotion.

### Incremental allocation-accounting boundary

V8's [compiler Zone](https://chromium.googlesource.com/v8/v8/+/40df2d08a0652958ef7c87d6ed9209fd16487f14/docs/heap/zone-allocator.md)
owns phase-local containers and obtains storage through an accounting
allocator. Apply the same ownership principle incrementally: one candidate
work item owns a bounded accounting memory resource, initially used by the
temporary closure-site index. Charge requested bytes before upstream
allocation; roll the charge back on failure and release it on deallocation.
The resource is thread-safe and outlives the index. Budget exhaustion is a
typed deterministic candidate rejection; actual `bad_alloc` is transient
pressure and follows the bounded retry policy. The checked original remains
executable in both cases. Shutdown joins work before destroying the resource.
Test limit, rollback, deallocation, concurrent charges, alignment and candidate
fallback on both targets. This initial resource does not cover allocation
overhead, decoded tables, other indexes, compiler scratch, or retained code;
it cannot authorize ordinary-path promotion or be reported as a total peak
budget. Those owners must migrate into a single shared generation accounting
contract before the budget is complete.

The ARM64 candidate path now freezes its temporary canonical component with the
original immutable value-layout owner and the candidate memory resource. The
product-session regression measured 32,790 bytes retained and a 37,794-byte
peak; a budget equal to the retained amount rejected derivation and unwound to
zero reserved bytes. This accounts that intermediate component's routed
candidate allocations. It does not account all `republish_optimized` scratch,
allocator overhead, or platform allocations, so the total candidate peak is
still unknown and automatic product-pump promotion remains disabled.

The closure proof's plan and site vectors can outlive the background work
item when a generation is published or pinned by old frames. Their allocator
must therefore be retained by the proof itself, declared before the vectors
so it is destroyed after them. Use the same candidate accounting resource for
the temporary index and retained proof vectors. A failed preparation discards
the vectors and returns their reservations; a published proof retains both
vectors and their charges until the last generation/frame owner releases it.
Direct checked callers without a candidate resource continue to use the
default allocator. Test failure before publication, resource lifetime after
background work retirement, invalidation with old roots, and final release.
These vectors and index are still only a subset of candidate allocations.

The candidate derivation proof and host-binding proof also retain plan, source
and site vectors during preparation and owner-side admission. Allocate those
vectors from the same candidate resource, with each proof retaining the
resource until its vectors are destroyed. They are discarded after publication
or failure, whereas the closure proof can remain pinned by generations and
frames. No budget-owned memory may outlive its resource, and no source body,
host owner or checked plan loses its existing independent lifetime. A budget
failure remains a deterministic optional-promotion rejection. Test exact proof
identity, OOM, cancellation, admission, retained old roots and final resource
release; checked tables, compiler scratch, code and allocator overhead are
still outside the budget.

### Retire canonical construction tables before candidate freeze

Once optimized republishing returns successfully, the new checked source owns its
published tables and retains the shared catalog, compilation graph, lowering
context, construction references, storage sources, and relocation metadata it
needs. The intermediate canonical source is no longer an authority for the
candidate freeze. Release the caller's canonical owner before freezing the new
component, so its private table storage does not unnecessarily overlap the
candidate's component and plan allocations. Shared owners remain live through
the optimized source; existing original roots and publication proofs are
unchanged. Cancellation or failure must still discard the candidate and leave
the original runnable. Verify source, linked and artifact derivation, host and
closure proof admission, invalidation and cancellation on both Linux targets.
The retained bytes and actual peak reduction are unknown, and this lifetime
change does not account or bound all candidate allocations.

### Account leaf-inline rewrite scratch

The private candidate's leaf rewrite currently allocates mapping, cloned
instructions, roots, and staged call arguments independently of the candidate
budget. Pass the existing generation resource through optimized publication to
these temporary vectors. The resource is borrowed only during synchronous
rewriting, while the derivation proof owns it; temporary vectors release their
charges on success, refusal, cancellation, or exception. Exhaustion abandons
private candidate construction and preserves the original checked program.
Ordinary and AOT callers that supply no candidate resource retain the normal
allocator and behavior. Plan maps, output tables, region rewrites, admission,
and retained code remain outside this incremental accounting boundary; it is
not a whole-generation memory cap or permission to enable automatic promotion.
Validate low-budget exhaustion and unchanged original execution, successful
rewrite and cancellation on both targets before product integration.

### Account region-inline rewrite scratch

Pass the same synchronous candidate resource through region rewrites. Charge
block maps, remapping vectors, cloned instructions and operands, temporary
prefix and suffix copies, region blocks, and the temporary definition bitmap.
The rebuilt caller instruction and block vectors remain with the checked table
owner and are not yet charged. A budget exception discards the private
candidate; the original admitted caller remains unchanged. The resource
outlives each rewrite through the derivation owner. Default noncandidate calls
use the standard allocator. Validate limit rejection and successful rewrite
on both Linux targets and preserve cancellation and source/product contracts.
This remains partial accounting and does not bound generation peak memory.

### Account leaf-inline plan maps

Leaf plan creation allocates parameter maps before rewrite scratch. Carry the
same borrowed candidate resource into plan construction and store its mappings
in allocator-aware vectors. The optional plan is local to the synchronous rewrite
pass and must be destroyed before its owning candidate resource. Noncandidate
callers use the standard resource. On exhaustion, the candidate task fails before
publication; the original checked program remains authoritative. Test rejection,
successful rewrite, and zero residual reservations. Other candidate structures
remain outside accounting and the complete generation cap remains unproven.

### Account region-inline plan storage

Region planning allocates a block index, parameter maps, traversal sets, block
order and a per-function plan array before applying a rewrite. Charge these to
the same borrowed candidate resource for the full synchronous fold. Each plan
and its block order are destroyed before that resource; callers without a
candidate use the standard resource. Exhaustion discards the private candidate
without publishing mutations. The recursive callable, graph analysis, rebuilt
tables, checked admission and code are not yet covered; this is not a complete
peak-memory bound. Test plan and rewrite rejection and successful cleanup on
both targets, then verify the integrated candidate once storage permits.

### Account region call-graph traversal

The region fold's cycle and asynchronous-descendant searches allocate a visited
set for each checked direct edge. Use the same candidate scratch resource for
that set and propagate it through both recursive searches. The set does not
escape the synchronous fold, and an allocation failure discards the private
candidate. Cancellation, cycle rejection, asynchronous boundary checks and the
original checked execution contract are unchanged. Other structures, including
retained output tables and the planning callable, remain outside the budget;
no total peak-memory limit follows from this change.

### Eliminate duplicate table writes during package linking

The checked table linker copy-constructs each function from its source before
relocation. Reassigning its descriptor and five already-copied arrays from the
same source duplicates writes on every function without changing the resulting
value. Remove those redundant assignments; the initial complete copy still owns
independent buffers, and the existing type, literal, function and global
relocations and all admission checks remain unchanged. Allocation failure still
abandons the private linked result. This is a source-level cost attribution,
not a measured end-to-end improvement. Verify the checked table linker's output,
source and artifact behavior, and replacement correctness before performance
comparisons; the current generation does not yet have such evidence.

### Remove region-plan recursive callable allocation

The region-plan depth-first traversal uses a self-recursive `std::function`.
Replace it with a generic self-parameter lambda so traversal requires no
heap-allocated callable and shares the existing budgeted traversal sets. The
walk order, cycle and invalid-edge rejection, recursion and checked fallback
remain unchanged. The plan's existing 16-block maximum bounds this recursion.
Validate branching, cycles, invalid control flow and budget exhaustion on both
targets; this does not cap table storage or establish performance improvement.

### Account storage-envelope identity lookup scratch

Complete unit envelope encoding rebuilds an identity-to-slot hash map for each
unit. Charge this temporary map to the generation resource when encoding as
part of private candidate capture; keep ordinary encoding on the standard
resource. The map is local to the synchronous encode call and cannot outlive
the derivation proof's resource. Budget exhaustion aborts private candidate
construction and leaves the original checked program runnable. This does not
charge the encoded table wire, final envelope, table decoding, hash-table
allocator overhead or retained units, so it does not establish a total bound.
Preserve all table re-encoding and validation under the caller's limits and
verify multi-unit capture and failure recovery before product integration.

### Account temporary checked-table wire during unit envelope encoding

Envelope encoding re-encodes the admitted unit table and retains the temporary
wire while assembling the complete transport. Route this temporary vector and
its growth through the same candidate resource; use the same encoding and
admission algorithm for ordinary and candidate calls, with the standard resource
for ordinary encoding. Its allocator is borrowed only within the synchronous
envelope call and is destroyed before the resource-owning derivation proof.
Limit failure propagates as candidate failure, with all temporary reservations
released; no partially constructed envelope escapes. Preserve byte equality,
validation against current limits, canonical ordering and failure semantics.
The final envelope, graph codec, owned units and retained checked tables are
still unaccounted, so this is not a total generation budget. Verify exact bytes,
zero-budget recovery and both target component suites before activation.

### Account temporary type-section wire

The checked-table encoder constructs a complete type-section byte buffer before
writing the table buffer; those allocations overlap. Charge the temporary type
wire to the same candidate resource during candidate table encoding and keep
the existing validation and canonical encoding algorithm. Ordinary callers
use the standard resource. The type wire and table wire are synchronous
borrowers of the same resource and are released on completion or exception;
partial generation is never published. Final envelope buffers, decode tables,
retained code and allocator overhead remain outside the budget. Verify exact
wire parity and partial-allocation exhaustion on both target component suites.

### Account transient complete-unit envelope during private capture

Private capture encodes a complete unit only to validate and count its exact
wire size before retaining the immutable unit. This envelope can overlap the
candidate's temporary checked-table and type-section wire buffers. Encode that
short-lived result with the same candidate resource, using the same serializer,
validation and byte representation as the public unit encoder. The resource
borrow is synchronous and the result cannot escape capture. An exhausted budget
abandons private generation; the original checked program remains valid. Public
encoders retain their standard-vector return and standard allocation behavior.
The unit's retained wire, decoded tables and compiler output remain outside the
budget; this does not establish a full generation memory bound. Verify parity,
limits, multi-unit capture and failure recovery on both targets.

### Account retained private storage-unit wire

A private candidate capture constructs immutable storage units whose canonical
checked-table wire remains live in the resulting source catalog. Make the unit
own its wire in a polymorphic vector, retaining the candidate resource as a
shared owner declared before that vector. Encode directly into that resource;
never substitute a separately estimated size. Captures of existing catalog units
keep their original independent owners and are not charged again. Ordinary
creation and decoding use the standard resource and retain the same wire format,
validation and execution admission. A budget exception destroys the private
unit and leaves the original checked generation untouched. The resource must
survive every unit, candidate, or old frame that retains the unit and must be
released after the final vector. Test exact byte parity, aggregate exhaustion,
shared ownership after the originating task is dropped, cancellation and both
Linux targets. Decoded tables, optimizer output and allocator overhead are not
covered, so ordinary automatic promotion remains disabled.

The first retained-wire component regression failed because its old resource
lifetime assertion released the derivation, closure map and host proof but still
held the module proof. The module proof intentionally owns the candidate, and
the candidate catalog now correctly owns budgeted units. The regression must
assert the resource remains live through that module proof and expires only
after it is released. The failed run remains evidence; rerun both targets with
that ownership chain explicitly checked.

### Preserve accounting across storage-unit ownership

A checked storage unit is an immutable shared owner, not a copyable value. The
standard polymorphic allocator selects the default resource on container copy;
therefore an implicit unit copy could retain the original accounting owner
while silently allocating its wire elsewhere. Explicitly prohibit copying and
moving the unit itself. Owners continue to move and copy `shared_ptr`s, while
factory construction moves the already-accounted wire into its sole unit.
This also prevents accidental allocator-incompatible swaps. Microsoft STL's
[polymorphic allocator implementation](https://github.com/microsoft/STL/blob/main/stl/inc/xpolymorphic_allocator.h)
shows the default-resource selection on copy. Check noncopyability at compile
time and rerun storage-unit identity, decode, fallback and lifetime regressions.

### Decoded function-table accounting boundary

`CheckedProgramTablesCodec::parse` materializes function rows directly into
`CheckedFunctionTables`. These rows remain live after decode and can be copied
for relocation or independently pinned by published bodies. A superficial
change from their standard vectors to PMR vectors is unsound: copying an
allocator-aware container may select a different resource, and unequal-resource
move assignment may allocate. In particular, deferred body publication
requires `CheckedFunctionTables` to be nothrow move-assignable after the final
allocation in its commit transaction. Any accounting migration must preserve
that exact property, account copies to the destination generation, retain the
resource through independently pinned bodies, and preserve budget-failure
fallback before publication. The current implementation does not yet meet this
requirement; no complete allocation cap or automatic-promotion claim follows.

### Allocator foundation for decoded function rows

Use a typed allocator that retains the candidate resource with shared ownership
and explicitly propagates it on move assignment and swap. This permits vector
move assignment to remain noexcept while independently pinned rows keep the
resource alive. Default construction uses ordinary allocation. Copies retain
the source allocator by default; a copy into a different generation must
explicitly supply that destination allocator, never charge the original by
accident. Bound every requested byte through the existing atomic resource and
release on container destruction. Test move assignment, cross-resource swap,
copy with an explicit destination, exhaustion, cleanup and resource lifetime on
both targets before adopting it in checked function tables. This allocator alone
does not account decoder tables, allocator overhead or complete candidate peak.

### Account decoded and copied checked instruction arrays

Route the `CheckedFunctionTables` instruction vector through the shared-owner
allocator. Candidate-owned unit decode constructs each function with the
candidate resource before its first reserve; normal decode uses the standard
allocator. Copy construction carries the source resource so candidate table
linking, optimized republishing and independently pinned body snapshots remain
charged for their full lifetimes. Cross-generation copies must use an explicit
destination allocator, and the existing no-throw whole-function move assignment
must remain true for deferred publication. Region rewriting constructs its
replacement instruction vector using the caller's allocator before committing.
Budget exhaustion discards private candidate construction, leaving the original
checked program and existing frames unchanged. This covers instruction-vector
allocation, not all checked tables, source snapshots, type graph, code or
allocator overhead. Verify codec parity, function copies, no-throw publication,
old-frame ownership, failure and cancellation on both Linux targets before any
ordinary-path activation.

### Account remaining decoded function rows

Extend the shared-owner allocator to function parameters, blocks, phi inputs,
call arguments, declared cleanup rows and canonical value/local type roots.
Each vector carries the candidate resource through decode, copy, move and
independently pinned function bodies; the publication transaction keeps its
no-throw move assignment. Rebuilt region blocks use the destination allocator.
Conversions to independent admission fact vectors copy by iterator and retain
their existing owners. `derived_cleanup_regions` stays on the standard
allocator: `view()` currently performs its lazy initialization under a
`noexcept` signature and must not turn an expected budget rejection into
termination. Failure during private construction cannot publish a candidate.
Test zero-budget rejection, retained lifetimes, region rewrite, body admission,
GC, cancellation, source/program/AOT correctness on both target identities.
The derived cleanup vector, top-level tables, type graph, other compiler scratch
and code remain outside the budget; automatic promotion remains disabled.

### Direct-code build dependency integrity, 2026-11-03

The x86 product links a CMake-owned component archive into a Zig-built test.
The failed acquisition did not rebuild `component_baseline_x86.cpp.o`; an
unmodified semantic recompile passed. A separate CMake/Make fixture demonstrates
that a changed header installed with an older timestamp can leave an old object
in place, producing incompatible layouts when another translation unit rebuilds.
The exact historical object inputs were not recorded, so this mechanism is a
supported inference for the original failure, not a proven identity match.

The direct-code owner must bind every reused object to the content and include
lookup identity of its compilation inputs, not only to target and timestamps.
A repair must run under the existing build lock before the archive is consumed,
retain separate target/toolchain/configuration state, fail closed on missing or
unreadable dependency metadata, and not publish a new state record until the
corresponding object has been rebuilt successfully. Interrupted builds must not
mark stale objects as current. Preserve the previous object and evidence until
the owning build no longer uses them. Avoid invalidating LLVM, libc++, or other
unrelated targets merely because one project header changes.

Acceptance requires a real incremental CMake direct-code build: compile a
baseline, replace a reachable header with different bytes and an older timestamp,
verify the consuming object and archive are rebuilt, and check runtime behavior.
Also verify unchanged inputs reuse the object, missing dependency information
fails closed, and interruption does not acknowledge incomplete output. Run each
architecture only in its own target environment. The full x86 component suite
must then pass on the original, uninstrumented source snapshot. GNU Make uses
prerequisite timestamps for rebuild decisions; `OBJECT_DEPENDS` alone has the
same newer-than-object limitation, so merely adding a header as a dependency
does not satisfy this requirement.

The initial implementation binds both full SHA-256 content and include-namespace
identities to the direct-code CMake C++ flags. A changed identity causes CMake to
rebuild its direct-code C++ graph, even when a changed header has an older mtime;
unchanged identities retain ordinary Make reuse. The compiler command is keyed
within the existing target-specific build directory and does not rebuild Zig's
LLVM or libc++ caches. This is deliberately coarse: any content change within
the scanned project roots can rebuild the CMake direct-code graph, including
assembler sources. Its latency and storage cost must be measured, and a verified
per-translation-unit content scheme may replace it. It is not yet validated on
an actual product build or both target identities. The existing locked build
entrypoint remains responsible for preventing concurrent mutation.

### Candidate snapshot destination ownership

The canonical capture snapshot now uses `clone_function_rows_into` to allocate
function rows in the destination candidate resource. The clone materializes
derived cleanup rows into its accounted `cleanup_regions` vector and allocates
function signature/result indexes plus the function-name, source-offset, and
source-path row arrays, outer function-body container, host identity maps,
scalar global rows, global type/binding rows, initializer indexes, capture rows,
and capture type indexes through the same destination resource. Host validators
and the checked table codec accept the allocator-aware map type directly. The source lowerer is
parameterized by the capture row allocators, so ordinary source construction
keeps its default allocator while candidate tables write directly into their
destination resource using the same checked lowering logic. Name and path
payloads remain ordinary `std::string` allocations. The clone no longer copies
the recomputable cleanup cache into an ordinary vector. Ordinary `view()` and
candidate cloning share one cleanup derivation routine.
The checked source remains unchanged, copy assignment retains the preselected
destination allocator, move publication remains nothrow, and a budget failure
releases partial destination allocations.

The standalone allocator fixture verified index values, destination ownership,
cleanup row parity, and rollback when the cleanup allocation exceeds budget. The
maintained component product test translation unit passed a cache-free
syntax-only check, and the existing ARM64 macOS Debug product passed the route
boundary smoke (`ROUTE_INDEX_PASS`). The fixture now charges 8 bytes for the two
function indexes and 24 bytes for two derived cleanup rows; the 148-byte total
also includes its block and instruction rows. These are allocator-requested
fixture bytes, not a bound on total generation peak memory. The guarded ARM64
macOS Debug `test-component-product` suite was rebuilt and passed after wiring
the test. Its exact target, result, and cache effects are recorded in
`docs/plan/evidence/aarch64-macos-candidate-index-accounting-20261103-local/guarded-product-suite.json`;
the cache-free fixture and route checks are in
`docs/plan/evidence/aarch64-macos-candidate-index-accounting-20261103-local/result.json`.

The maintained product suite passed for cleanup rows and signature/result
indexes in the previous round. The later provenance-vector extension has only
passed its standalone allocator fixture and a cache-free syntax check; the
outer function-body container extension also passes those checks but has not
yet been rebuilt through the maintained product test step. The container
fixture charged 464 bytes for one outer function-table row and 80 bytes for
one global, its type/binding rows, and one initializer index, reaching 696
bytes. The capture-row fixture adds 20 bytes for one capture and its type index,
reaching 716 bytes. The current fixture adds 80 allocator-requested bytes for
one entry in each host identity map, reaching 796 bytes. These map allocations
include the observed libc++ bucket/node requests for this fixture and are not a
portable map-overhead constant. The cache-free checks, measurements, and source
hashes are recorded in
`docs/plan/evidence/aarch64-macos-candidate-host-map-accounting-20261103-local/result.json`.

The literal pool now uses the same candidate resource for both its row vector
and each string payload. Candidate clones explicitly target the destination
generation; copy assignment keeps that destination allocator, and append stages
new literals in the same resource before publishing them. Source-unit literal
prefix replacement also preserves its current resource instead of silently
moving to the default allocator. A cache-free ARM64
macOS fixture charged 176 bytes for its vector and one 128-byte literal, and
the cloned pool charged the same amount in a separate resource; staging a
prefix replacement peaked at 392 requested bytes. Zero-budget clone rejection
released all partial allocations. Source and linked owners continue using the
default allocator. Evidence is recorded in
`docs/plan/evidence/aarch64-macos-candidate-literal-accounting-20261103-local/result.json`.

Checked type graph clones now route the node table, roots, canonical
representatives, and every node's names, module path, child edges, field names,
variant tags, and nominal arguments through the candidate memory resource.
Copies explicitly preserve the destination allocator; source capture, linking,
and decoded source owners retain their existing default resource. A cache-free
ARM64 macOS fixture charged 1,584 bytes for the cloned graph and verified that
nested strings/vectors use the candidate resource and zero-budget cloning
releases partial allocations. Evidence is recorded in
`docs/plan/evidence/aarch64-macos-candidate-type-graph-accounting-20261103-local/result.json`.

Function names and source paths now use candidate-aware strings in candidate
tables. Deep snapshot cloning and budgeted artifact decode select the
destination resource for both the outer rows and long string payloads; ordinary
source/link owners and unbudgeted artifact decode keep the default resource.
Diagnostic consumers copy into their existing `std::string` owner at the
profile/formatting boundary, so the candidate string type does not escape into
host APIs. The cache-free ARM64 macOS combined table fixture charges 1,132
bytes total, including 304 bytes for long name/path payload allocations. The
test verifies destination allocator ownership and exact contents; evidence is
recorded in
`docs/plan/evidence/aarch64-macos-candidate-function-string-accounting-20261103-local/result.json`.

This still closes only parts of the candidate snapshot boundary. Compiler
scratch, generated code, deferred link/freeze temporaries, and upstream
allocator overhead remain unaccounted. Linux ARM64 and x86 qualification is
pending, so automatic promotion remains disabled.

The retained `CheckedStorageUnit` owner now routes function identity rows,
function relocation rows, and canonical global-owner rows through the same
candidate resource that owns its wire and decoded tables. Ordinary owners keep
their default resource. Export rows now use a PMR vector, and both
`module_context` and `link_name` payloads use that same candidate resource.
The cache-free fixture measured 1,504 requested bytes for its candidate unit,
verified exact wire parity, rejected a zero-byte budget without retained
allocations, and observed the counter return to zero on release. The maintained
product-session fixture also asserts destination-resource ownership, but the
product suite has not run against this source revision. Temporary
export-projection map nodes now allocate through the caller's scratch resource;
their keys are string views into retained export rows, avoiding uncapped key
string copies. The capture path's other temporary structures, link/freeze
allocations, compiler scratch, generated code, and upstream allocator overhead
remain outside the bound. Product capture behavior has syntax coverage but no
maintained runtime test on this source revision.

### Remaining snapshot allocation inventory

The source audit confirms `clone_function_rows_into` now copies function
name/path string payloads into the destination resource. Literal strings and
checked type graph data also allocate there. Retained storage-unit identity,
relocation, and canonical-global rows use that resource as well. The host identity maps,
outer `functions_` buffer, scalar globals, global
types/bindings, initializers, captures, capture type indexes, and function
name/source provenance row buffers now use the destination resource. Storage
unit export rows and both strings per export use it too. Export-projection map
nodes use the scratch resource and view retained strings. Other capture
temporaries, compiler scratch, generated code, deferred link/freeze temporaries,
and upstream allocator overhead still need bounds. Recording only retained
table rows cannot establish a complete generation bound. The
`ComponentCandidateMemory` counter measures requested bytes routed through
it and does not include upstream allocator overhead. Automatic promotion remains
disabled until all retained and temporary allocations have an allocator-backed
bound or a separately proven conservative bound.

### Charge the checked component owner shell

The retained `CheckedComponentProgram` object and its `shared_ptr` control
block are allocated through the candidate resource. The component stores that
resource as its first member so it outlives all later-declared candidate-owned
state during destruction. Only `freeze_shared_values` forwards this resource;
ordinary source publication and artifact restoration retain their existing
allocation behavior. Exhaustion rejects private candidate construction and the
original checked component remains authoritative. This closes only the owner
shell allocation. The freeze builder's standard-container buffers, package
catalogue temporaries, checked layouts, nested deferred work, compiler scratch,
generated code and allocator overhead remain outside the hard bound, so the
whole-program promotion path remains disabled. A cache-free syntax-only check
passed for the maintained component-session translation unit; the product
runtime test and both Linux target suites have not been run for this change.

### Charge the frozen function-body snapshot

The `freeze` builder copies every checked function row into a stable snapshot
because deferred publication can replace source-table entries while plan and
call-site builders run. For a private optimized candidate, allocate the
snapshot owner, outer row vector, and each row's nested arrays from the same
candidate resource. Preserve the original ordinary-copy behavior for source
publication and image restoration. The snapshot remains pinned by its builders
and is released with their last reference; budget exhaustion aborts private
construction without changing the original owner. This accounts for the
snapshot table payload and allocator-requested control storage, but not all
other `freeze` containers, `ValueLayout` nested arrays, builder closures,
compiler scratch, allocator overhead, or allocations inside deferred workers.
The candidate remains disabled until those paths are bounded and runtime
lifecycle tests pass.

### Account candidate value-layout construction

Candidate `CheckedValueLayouts::build` now retains the candidate resource and
routes its layout rows, nested child-offset arrays, canonical resource-kind
map, DFS visit-state array, and traversal stack through it. The per-component
resource-shape list in `CheckedComponentProgram::build` uses the same resource.
Ordinary source construction and artifact hydration keep their existing
default/serialized owners. A focused C++ test compiled and ran successfully; it
observed nonzero accounting while the candidate layout existed and zero after
release, and a zero-byte limit rejected construction with no residual charge.
The product-session translation unit passed syntax-only checking.
This does not account for the other `freeze` containers, closures, compiler
scratch or allocator overhead, and is not a complete generation peak bound.

### Charge the retained function descriptor table

The component's primary `FunctionDescriptor` array now uses the candidate
resource during private optimized freeze. Its allocation scales with the
checked function count and remains owned by the candidate component. Ordinary
components use the same vector with its default allocator. The descriptor
shared-local bitmap and direct/closure/indirect call-site index arrays now use
that resource too. Candidate call-site admission stages those three index
arrays in the same resource and transfers them to the descriptor only at the
existing commit point; allocator propagation preserves the no-throw swap
contract. A product-session translation-unit syntax check passed, and the
focused layout test still passes. Root-state owners are also candidate
allocated. Certificates, other call-site state buffers, plan objects and other freeze tables remain outside the budget;
budget exhaustion remains a checked-candidate failure, and automatic promotion
remains disabled.

### Charge per-function publication state

The candidate now charges the outer function-plan, call-site, shared-local and
instruction-kind state tables; each retained state object and shared control
block; call-site published/error-slot vectors; and the shared-local snapshot
rows retained by plan builders. Plan and call-site builder shared owners use
the same resource, as do root-state owners. Their execution and commit ordering
is unchanged: call-site indices stage privately and transfer only at the
existing commit point. The maintained product-session translation unit passes
syntax-only checking. Error-string payloads, `std::function` internal storage,
other freeze state, function-plan payload vectors and deferred compiler work
remain unbudgeted; no automatic promotion is enabled.

### Account retained function-plan storage

Candidate `FunctionPlan` objects and their shared control blocks now use the
candidate resource. The CFG block-index vector, block-plan outer array,
shared-local and direct/closure/indirect index arrays, and native instruction
storage use the same allocator. Candidate closure-code flags share a
budget-allocated atomic owner with their descriptor. Artifact/source plan
construction keeps the default resource. Existing frame/body ownership,
operation ordering, checked fallback and native span rebinding are unchanged.
`BlockPlan` predecessor maps charge their bucket/node storage and each transfer
row to the candidate resource; row creation explicitly selects the same
allocator. `ComponentOperationTable` receives that resource from `FunctionPlan`,
so eager operation rows and lazy materialization capacity also use it. Ordinary
artifact hydration retains its default allocator. The product-session
translation unit passes syntax-only checking. Zero-budget/release-to-zero
regressions were added for these owners but have not been executed. CFG
feedback, frame-layout/target owners, `std::function` internals and deferred
compiler scratch remain outside the budget; automatic candidate publication
remains disabled.

### Charge CFG feedback and frame-layout owners

Candidate `CheckedCfgBackedges` successor and resume tables now use the
candidate allocator. `ComponentFrameLayout` routes its retained value ranges,
shared-binding indices, reference-value indices, object and shared control
block through that same resource when created by a candidate component.
Artifact restoration keeps the default allocator. Regression assertions cover
zero-budget rejection and release-to-zero for both owners. The focused layout
test compiles and passes with its frame-budget assertions. The product-session
translation unit passes syntax-only checking; its CFG feedback regression has
not been executed in the product suite. A standalone CFG-owner probe passes
zero-budget rejection and release-to-zero. Call-target owners, `std::function` storage,
remaining freeze containers, compiler scratch and allocator overhead remain
outside the budget, so whole-program candidate publication stays disabled.

### Charge package registries and admission projections

Private candidate components now account the retained package identity map and
deterministic package catalog, plus the package/body-count maps, encountered
package sets, ordered binding identities, host-resource projection, signature
snapshot, and per-function frame-shape projections. These are routed through
the existing generation resource; ordinary components keep default allocator
behavior. The product-session translation unit passes syntax-only checking.
Package-view objects, their binding/global rows and validation sets now use the
candidate resource, including the shared control block. Their source-publication
path retains the default allocator and move behavior. `ensure_shared_locals`
and its lexical-slot/build scratch inherit the output vector's allocator, so
candidate freeze charges that work while ordinary callers keep the standard
allocator. Diagnostic strings, remaining freeze state, compiler scratch and
allocator overhead remain outside the budget. This is still a partial bound;
candidate publication remains disabled pending owner coverage and runtime
limit/lifetime checks. Zero-budget cleanup/release assertions cover package
views and shared-local projection in the product-session suite; the suite has
not been run. The focused component-program translation unit passes syntax-only
checking with the added package-view regression.

### Charge per-function call targets and call sites

`ComponentCallTarget` and `ComponentCallSite` now derive the candidate resource
from their retained frame. Their object/control-block storage, parameter and
argument rows, plus target formal/destination validation scratch use that
resource. Component freeze also stages target parameters and caller arguments
there. The ordinary path still uses its default allocator; canonical signature,
slot, destination, receiver, and generation-owner checks are unchanged. The
standalone checked-type/frame/call-site budget probe passes and releases its
reservation to zero; product-session and component-program translation units
pass syntax-only checks. A maintained release-to-zero assertion was added to
the component-program test but that product-linked executable was not run.
Other freeze data, diagnostic/error storage, deferred compiler scratch and
allocator overhead remain outside the budget, so whole-program promotion stays
disabled.

### Charge checked shapes and certified body snapshots

The candidate's `CheckedValueLayouts` owner/control block is now budgeted in
addition to its graph/layout buffers. Each non-lazy body certificate's copied
`CheckedFunctionTables` is cloned into the candidate allocator, and both that
body owner/control block and the certificate/control block use the generation
resource. The certificate still pins the exact published source-body snapshot
and its existing checked identity; no validation or fallback boundary changed.
Standalone call-target/call-site and checked-body owner probes pass, including
release-to-zero. Product-session and component-program translation units pass
syntax-only checks; their product-linked runtime tests were not run. The
linked-program owner, its maps, other freeze temporaries, compiler scratch and
allocator overhead remain outside the budget, so candidate promotion stays
disabled.

### Charge linked-program identity closure

`CheckedLinkedProgram` now retains the generation allocator owner and routes its
identity-to-index maps plus object/control-block storage through that resource,
even when the authenticated metadata was originally allocated on the default
resource. Default source/artifact construction continues to use the default
resource. A standalone lifecycle probe confirms binding, freezing, forward
lookup, and release of candidate reservations to zero. The component-program test translation unit passes
syntax-only checking. Remaining freeze/compiler scratch, diagnostics,
`std::function` internal allocations and allocator overhead are not yet fully
accounted; the complete peak-memory bound is therefore still open and
whole-program candidate publication remains disabled.

The lazy call-site builder's retained call-index vector and checked-image
call-site map are now candidate-owned from initial construction. This avoids
unaccounted default-heap allocation followed by long-lived capture in the
generation's deferred builder. The component-program test translation unit
passes syntax-only checking. The full product-session translation unit could
not be checked on this host because `bcrypt.h` is unavailable. Builder captures,
type-erased callable storage, local-root staging, native-call proof vectors,
diagnostics, compiler scratch and allocator overhead still prevent a complete
peak-memory claim; publication remains disabled.

### Charge stable call-site tables

Candidate `StableSiteTable` instances now use the generation resource for
stable entry objects, ownership storage, immutable pointer snapshots, snapshot
control blocks and prepared append buffers. Default-constructed tables retain
the ordinary allocator path. Entry address stability and atomic snapshot
publication are unchanged. A standalone candidate-limit sweep verifies the
published three-entry snapshot, release-to-zero, and no visible append when a
budget exception interrupts preparation. The component-program test translation
unit passes with the repository warning flags. The full product-session syntax
check is unavailable on this host because the Windows `bcrypt.h` dependency is
missing. Native-call proof payloads, deferred builder callable storage,
runtime-local scratch, diagnostics, compiler work and allocator overhead remain
unaccounted, so candidate publication stays disabled.

### Charge deferred native-call proof owners

Candidate `NativeCallState` and `NativeCallPlan` objects, parameter move rows,
nested per-parameter reference leaves, the flattened reference-leaf map, and
scalar-parameter source rows now use the same generation resource. The two
generation-retained function-plan and call-site builder closures use explicit
candidate-allocated type erasure because C++20 `std::function` provides no
allocator for heap-backed targets. The plan continues to pin the exact checked
caller/target body and plan owners and is published through the existing atomic
state. A candidate-limit sweep validates
readable published data, no partial publication on allocation failure, and
release-to-zero; component-program syntax checking passes with repository
warning flags. Product-linked OOM and checked
fallback behavior could not be rerun on this host because the product-session
translation unit requires unavailable `bcrypt.h`. Compiler-job callable
storage, runtime-local staging, diagnostics, compiler work and allocator
overhead remain outside the complete peak bound, so promotion remains disabled.

The retained function-plan and call-site builders now use
`ComponentCandidateFunction`. Its erased callable model and control block are
charged to the generation allocator, avoiding the default-heap target storage
inside C++20 `std::function`; the signatures and publication synchronization
remain unchanged. A candidate-limit sweep validates invocation and
release-to-zero. Compiler-job callables, runtime-local scratch, diagnostics,
deferred compiler work and allocator overhead remain outside the complete
peak-memory bound, so optimized publication remains disabled.

### Charge root-liveness analysis and retained maps

`ComponentRootLiveness::build` now accepts the candidate memory resource.
Candidate CFG topology, dataflow bitset arena, temporary use/definition and
worklist rows, cleanup-region traversal, retained per-instruction maps, and the
result owner/control block all use it. Candidate component admission also
charges package/global validation sets, deferred call-site index snapshots, and
local-root scratch. Ordinary callers pass no candidate resource and retain
default allocator behavior. The root-liveness regression executable passes its
existing semantic cases plus candidate release-to-zero and one-byte-budget
rejection checks; component-program syntax checking passes with repository
warning flags. Deferred compiler jobs/results, some image/closure payloads,
error strings and allocator overhead remain outside the complete peak bound.
Product-session parity and OOM fallback are not established, so promotion stays
disabled.

### Charge deferred-body generation indexes

The in-flight function set and completed-result map retained by a component
generation now use its candidate allocator. This charges bucket and node
storage while preserving the same mutex-protected single publication,
authenticated body identity, and retry/cleanup behavior. The result payloads
still retain source/compiler-owned allocations and are not yet fully charged.
Component-program warning-enabled syntax checking and root-liveness semantic
plus allocation-budget tests pass. The full product-session gate remains
unavailable on this host because `bcrypt.h` is missing; optimized publication
remains disabled until the whole candidate peak and fallback behavior are
verified.

### Charge lazy operation hydration

`ComponentOperationTable` now stores its lazy state and erased materializer in
candidate-owned allocations. Checked-image hydration builds a candidate-owned
normalized operation array with candidate-owned operand rows before capturing
it for lazy materialization. The operation plans continue to borrow immutable
operand spans from that retained owner; `call_once` remains the sole publication
boundary and failed materialization remains retryable. The operation-table
test executable passes six contract groups, including candidate-budget failure
cleanup; checked component syntax passes with repository warnings. Compiler
job/result payloads, other closure/source owners and allocator overhead still
prevent a complete total-peak claim. Promotion remains disabled pending full
product integration and correctness verification.

Candidate closure capture rows now use the generation allocator. Checked-image
normalized operation rows and their operand arrays, plus the retained lazy
operation materializer/model, are candidate-owned as well. This preserves the
existing stable-site publication, `call_once` operation publication, and
operand-span lifetime contracts. Operation-table semantic and budget-failure
tests, root-liveness semantic/budget tests, and component-program warning
syntax checks pass. Full product integration/fallback remains unverified on
this host; deferred compiler result payloads, diagnostics and allocator
metadata still prevent a complete total-peak claim.

### Charge retained lazy diagnostics

Function-plan, call-site, root-map, and component-level last-materialization
diagnostics now use the candidate generation resource. The call-site error
catalog constructs each string with the same resource before publication, so
both the index and dynamically sized text count against the admitted budget.
On limit failure, plan/call-site construction clears its in-flight state and
notifies waiters before retaining the diagnostic; a failed diagnostic
allocation propagates as OOM and leaves no partial publication. Semantic
publication identities and checked fallback are unchanged. An allocator test
covers long-string accounting, limit rejection, and release-to-zero, and the
component translation unit passes warning-enabled syntax checking. Product
session correctness/OOM integration is still unverified on this host
(`bcrypt.h` unavailable); compiler-job/result storage and runtime scratch
remain outside the total peak bound, so optimized generation remains disabled.

### Charge deferred relocation catalogs

The immutable deferred-body relocation catalog was retained by both the
component certificate and the source materialization snapshot, but its vector
buffer used the default heap. It now uses `CheckedFunctionRelocationCatalog`,
whose allocator owner is shared by both publication records. The component
constructs the catalog from its candidate generation resource; source callers
use the same catalog type with its default allocator when they have no
candidate generation. The candidate charge is acquired before publication
and is released with the last catalog owner. A focused
retained-allocation/release probe and checked component syntax test pass.
Product-session fallback remains unverified on this host; its test translation
unit cannot be syntax-checked because `asmjit/core.h` is unavailable. Compiler queue/result allocations and
other runtime scratch remain outside the total peak bound.

### Charge relocated capture-type roots

Deferred compiler results retain private capture-type arrays for source
publication, while linked component relocation creates a second package-root
array. That relocated array used the default heap and remained attached to the
component result. `CheckedExecutableBodyResources` now distinguishes immutable
source roots from candidate-owned relocated roots and provides one read-only
span for consumers. Relocation builds the new array with the candidate
allocator, source publication copies from the span into its canonical table,
and coherence checks reject ambiguous simultaneous root owners. Candidate
allocator tests cover accounting, lifetime, access, and ambiguity rejection;
checked-component syntax checking passes. Full product-session semantics and
OOM fallback remain unverified (`asmjit/core.h` is unavailable to its test
translation unit); compiler job/result storage and runtime scratch still
prevent a total-peak claim.

### Charge asynchronous compiler-pool state

The component-owned compiler pool previously allocated its owner, worker-index
vector, queue blocks, task wrapper, and control block outside the
candidate quota. These generation-owned objects now use the candidate memory
resource. Worker-index capacity is reserved before the first thread starts, so
a quota failure cannot leave a running worker untracked. Task closures and
completion diagnostics are candidate-owned; completion uses the existing
synchronous caller/worker wait boundary and propagates worker exceptions.
If pool/task/queue allocation fails before enqueue, allocation failure
propagates through the existing typed OOM boundary. Deep lowering is not moved
onto the requesting runtime thread's smaller stack when quota rejects pool
construction. Each requested 8 MiB pthread stack also holds an
external-reservation lease in the same quota until the pool joins that worker;
if only some stack reservations fit, the pool starts only that many workers,
and failure to reserve the first stack propagates as OOM. Tests cover
queued execution, long completion diagnostics, exception propagation, budget
exhaustion without caller-thread execution, worker-count reduction,
external-reservation transfer/release, and release-to-zero. Thread-library metadata and lowering scratch/result owners
are still not fully represented by this quota; no total peak bound is claimed.
Product-session integration remains unverified because the generated
`cmark-gfm_export.h` dependency is unavailable to its test translation unit.


### Product-session verification of candidate-budget failure boundaries — 2026-11-04

The guarded ARM64 macOS Debug `test-component-product` suite now passes after integrating the candidate-owned state changes. It covers candidate-generation accounting/cleanup, native admission OOM preserving managed checked fallback, retryable lazy-plan/catalog/emitter/deferred-job failures, source generation retirement and drain, and synchronous/asynchronous source/program promotion publication. The suite also validates an 80-response HTTP product session and graceful SIGTERM drain. The exact test binary and source hashes are retained in `docs/plan/evidence/native-arm64-product-candidate-budget-integration-20261104-local/result.json`. This supersedes the earlier host-only limitation that the test translation unit could not be compiled due to generated/vendor headers.

The result is Debug correctness evidence, not proof of a complete peak bound or permission to publish optimized production code. Compiler job/result payloads, thread-library metadata, lowering/runtime scratch, and allocator overhead are still only partly accounted. The real Blog source/program/AOT package-session invalidation matrix remains open.

## Concurrent publication and retirement

LLVM ORC materializes code concurrently and tracks resource ownership through explicit resource trackers; a definition becomes callable only after its dependencies are ready ([ORC design](https://llvm.org/docs/ORCv2.html)). VJ keeps its checked execution fallback and single runtime, and uses a retained generation owner with a short publication lease rather than introducing ORC symbol stubs. Immutable plan identities are checked at admission; a monotonic owner epoch makes subsequent admission constant-time and invalidation returns new roots to the original generation. Already admitted roots retain their pinned plans until retirement.
