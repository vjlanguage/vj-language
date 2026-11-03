# Function-plan publication race

The existing lock-free admission check can observe a stale body/plan pair.
Before this change it then acquired the plan mutex and unconditionally cleared
the executable owner and publication pointer. A concurrent invalidator and
builder could have replaced that observation before the mutex was acquired.
That could clear a newer plan or touch an executable slot while a builder was
still active. This is a source-level race analysis, not a reproduced customer
failure or a measured performance improvement.

The fast path may still return an exact matching immutable body and frame plan.
On mismatch, it now enters the existing slow path, waits for the active builder
under the state mutex, and rechecks the current authenticated body and plan before
clearing anything. Already admitted frames retain their `shared_ptr` plan and
body. Allocation failure and rejected admission retain their existing behavior;
this change introduces no new execution tier or fallback.
The owning plan accessor also retries if an invalidator removes the publication
between its admission check and atomic acquire. The retry yields and is bounded
at 64 attempts; sustained invalidation reports an explicit failure rather than
spinning indefinitely. The concurrent invalidation test now exercises the
owning accessor, not only the readiness check. This latest change is unverified.

The explicit shape-mismatch invalidator uses the same ownership rule: it waits
until the builder has finished before inspecting or clearing the executable
slot. The builder writes that slot outside the mutex while `building` is true.
The deferred-body invalidator does not inspect the executable slot while its
builder owns it; this avoids waiting on a potentially reentrant publisher.
Duplicate body publication validates the frame size against SSA values plus
local slots, and verifies the currently published body identity, rather than
treating equal sizes as proof of equal generations or a valid frame with locals
as stale.

This repair does not yet establish a single atomic admission boundary for every
consumer: some call paths still read `functions()[index].executable` directly.
Those reads must be audited and replaced or proven safe before this work can
claim complete publication-race closure.

The scheduler's host-effect lookup uses the plan pinned by the active frame,
and verifies that it owns the frame's pinned body. It must not fetch the newest
global function plan after an activation has already started. A regression holds
a running job across invalidation and rebuild and checks that its effect lookup
still returns the original plan.

The root submission and callable checks now acquire an owning plan snapshot.
The managed-call, prepared asynchronous-call, and effect boundaries consume
the active frame's pinned caller plan. A missing pinned plan is rejected. These
additional scheduler changes are pending target-specific verification. Managed
and fused asynchronous target lookup also retains an atomic plan snapshot for
the admission operation. Synchronous call admission and closure capture
installation now retain an owning target plan rather than reading the mutable
slot; a child already bound to a plan keeps that plan. These changes and a test
that continues a checked activation while its global caller plan is invalidated
are pending target-specific verification. Other direct executable-slot reads
remain and require the same audit.

A deterministic continuation test exposed a separate operation-owner defect:
the active frame retained its plan, but instruction lookup consulted the
current global executable slot after invalidation. Both Linux targets failed
the same assertion, and the ARM64 diagnostic reported `execution has no
canonical operation owner`. The checked path now takes its operation from the
pinned plan, and allocating-kernel execution authenticates the operation against
that same plan. Native helpers without a pinned plan acquire an owning current
snapshot and reject mismatches. This repair is pending both target suites and
the complete correctness gate; the observed failure is not a performance result.
The aggregate executor now authenticates against the same owning plan instead
of the mutable executable slot, including allocating completion and scheduler
effects. The GC retry regression invalidates the function plan before the
allocation boundary; this new case remains unverified.
String-plan admission now receives the activation's retained function plan.
Its memoized proofs use weak plan ownership, verify the exact live owner on
every hit, and clear the table at 4096 entries, preventing stale addresses from
extending generation lifetime or authenticating a reused address. Native and
checked kernel paths propagate their pinned plan. These changes are pending
target-specific verification. The separate host string entry now obtains an
owning current-plan snapshot and rejects stale plans; no repository caller was
found. Active host effect completion and inline host calls now carry the
activation's pinned plan instead of looking up the current global body and
frame. Those host changes and the invalidation regression are not yet verified.

For host effects, carry the activation's immutable plan through the existing
inline-host and scheduler effect boundaries. The plan must own the supplied
body, operation and frame, and its frame must use the runtime's exact shape
owner. A mismatch is rejected before any host effect. The call borrows this
plan only for the synchronous completion; pending asynchronous services retain
their existing owned inputs and cancellation scope, not the borrowed pointer.
Inlining decline remains a checked scheduler handoff, and already published
effects are never retried. Migrate all host implementations and callers in one
change, then verify old-frame completion across invalidation, asynchronous
cancellation and shutdown on both Linux targets. These invariants do not by
themselves authorize publishing a second checked generation.
Host completion also verifies that the instruction address belongs to the
pinned body's instruction array before using its index; a copied or foreign
instruction is rejected without publishing a result or invoking a host effect.
This check and its regression are pending target-specific validation.

Fused asynchronous target validation, Task producer binding, native eligibility,
native-to-managed handoff, and asynchronous preparation in `ComponentJobFrames`
now retain plan owners as well. These changes still need checked fallback and
lifecycle coverage on both targets. Indirect selection, Await, effect completion
and handoff-table initialization no longer read the mutable executable slot in
`ComponentJobFrames`; missing pinned plans fail before publication, and the
handoff table uses a non-materializing atomic snapshot. These latest changes are
pending verification. Other owners still require audit, so passing the
scheduler-only suite does not prove concurrent invalidation is safe everywhere.
Trace construction, publication and activation must be checked together;
retaining a snapshot alone would not prove a safe invalidation boundary.
Both AArch64 and x86 native code builders also read mutable executable slots
after plan admission. Relocated code can embed addresses of plan operations,
so merely holding a snapshot while compiling is insufficient: each code
allocation and version must retain every plan that backs embedded pointers,
and dispatch must authenticate that the activation's physical plan matches the
code version. A stale or failed publication must hand back to checked execution;
invalidation cannot free metadata while a native activation holds it. Audit
lazy baseline compilation, image relocation, optimized versions and trace on
both targets together, with concurrent invalidation and deoptimization tests.
The native catalogs now retain the plans used by emitted code and image
relocations; optimized and trace versions retain their own plan, and native
entry requires and checks the activation's pinned plan. A mismatch hands off to
checked execution without consuming instructions, records a distinct
`PlanMismatch` reason and deoptimizes that activation so it does not repeatedly
retry the same stale code. Trace construction uses the
same owning plan and rejects a mismatched version. These changes are pending
both target suites, explicit stale-version tests and lifecycle verification.
The baseline catalog still keeps a single compiled entry per function. After a
plan replacement, a new activation safely falls back, but the catalog does not
yet compile and publish a replacement for that plan. This is a performance and
promotion gap: do not consider plan invalidation complete until replacement
compilation, bounded retention, stale publication, old activations and shutdown
are handled under one generation contract and measured on product workloads.
The existing feedback scheduler also treats `jit_published_`, `jit_scheduled_`
and a settled future as function-wide facts. Those flags cannot authenticate a
replacement plan: a later generation may remain checked forever even after it
becomes hot. A replacement must associate the attempted and published result
with its exact plan, reject stale completion, and distinguish a retryable failure
from a settled failure for that same plan. Old code and its plan must remain
alive for existing activations. Apply an explicit retained-code budget and keep
checked execution if the budget prevents safe admission; do not synchronously
compile a replacement on an HTTP request. Verify repeat invalidation, concurrent
old/new frames, compiler failure, capacity exhaustion and shutdown before
measuring the ordinary source and package paths.
The in-progress scheduler tracks each JIT attempt and publication by its
retained function-plan identity. A completed attempt for an older plan does
not block a new attempt, and compilation remains asynchronous. Native version
publication currently retains at most 16 versions per function; exhaustion
leaves checked fallback available. This is a count limit, not a global byte
budget or reclamation policy. Target-specific regression, stale-worker,
capacity, retirement and workload checks remain required before acceptance.
The ARM64 Linux product component suite for the recorded re-promotion source
passed synchronous and asynchronous re-promotion and the stale-worker race:
`docs/plan/evidence/aarch64-linux-native-repromotion-cap-20261102-local/`.
The Linux ARM64 product suite subsequently exercised 16 replacement plan
publications and rejection of a 17th while retaining the published catalog:
`docs/plan/evidence/aarch64-linux-native-plan-capacity-20261102-local/`.
An additional ARM64 product regression verified that after capacity is reached,
the replacement plan receives a plan-mismatch handoff without consuming its
execution quantum:
`docs/plan/evidence/aarch64-linux-native-capacity-handoff-20261102-local/`.
The earlier ARM64 attempt
failed its duplicate scheduling regression; its diagnostic is retained under
`docs/plan/evidence/aarch64-linux-native-repromotion-20261102-local/`.
The Linux x86-64 component suite, including the native cursor capacity test,
passed for its separately isolated target environment:
`docs/plan/evidence/x86-linux-native-repromotion-cap-20261102-local/`.
V8's lazy unlinking design defers removal of invalidated code until later
invocation while retaining code objects safely:
https://v8.dev/blog/lazy-unlinking. VJ's current change retains the physical
plan and checks it at entry; it does not yet implement V8's recompilation or
reclamation policy. A completed VJ replacement must provide those lifecycle
properties through its own checked runtime contract.
The earlier ARM64 suite passed baseline, optimized and trace stale-frame
handoff for generated and serialized code; the earlier x86 suite passed the
previously crashing indirect-host invalidation case. The required-owner API,
one-time deoptimization and retained-plan lifetime changes are newer and
remain under target-specific verification. Evidence:
`docs/plan/evidence/aarch64-linux-native-required-owner-20261102-local/summary.json`
and `docs/plan/evidence/x86-linux-native-plan-owner-20261102-local/summary.json`.
An additional regression runs old native code while another thread repeatedly
invalidates and rebuilds the current function plan. Both generated and
serialized code paths are covered. The ARM64 component suite passed this test
and the concurrent accessor retry case:
`docs/plan/evidence/aarch64-linux-native-admission-retry-20261102-local/summary.json`.
Version publication now rejects a plan already known to be stale. Invalidation
can still race after that check, so the frame/version identity check at native
entry remains the final safety boundary; a regression for stale publication is
pending on both targets.
Product entry and HTTP service effect admission now acquire owning plan
snapshots. HTTP effect completion validates the active body's instruction and
frame identity before constructing the service. These latest changes are
pending target-specific tests and representative HTTP lifecycle validation.

Native call plans acquire the current caller and target plan through atomic
snapshots. A cached call plan is reused only while those plan identities still
match and the checked body owners still match; target invalidation produces a new plan instead of silently reusing the
retired one. A frame-local cached call plan additionally has to match the
caller's pinned plan and the currently published target plan. A mismatch takes
the existing checked fallback rather than executing under a different layout.
The target-plan recheck adds work to the direct-call path; its performance cost
and benefit must be measured on a correctness-qualified producer.

Native child activation must retain the target plan from its authenticated
call plan while it creates the frame and executes it. Looking up the mutable
descriptor again after authentication can race invalidation or select a different
frame. Missing or stale proofs continue through the existing checked fallback;
the child activation owns the old immutable plan until it completes.

Acceptance includes concurrent rebuild of an invalidated plan while old plan
leases are held, on separate ARM64 and x86 Linux targets, followed by the
applicable complete correctness gate for any rebuilt producer. The concurrent
rebuild test exercises publication and retained owners but is not a deterministic
reproduction of the exact stale-read interleaving. A second stress case runs
explicit invalidation concurrently with plan construction. Performance remains
unknown. A duplicate-publication regression also requires the exact held plan
to survive re-publication of an identical body with a local slot.
