# Scheduler terminal outcome publication

Date: 2026-10-17. Status: revised design before production implementation;
coalesced-path qualification pending. Original hypothesis not confirmed.

## Baseline and reachability

Cohort: docs/plan/evidence/terminal-outcome-20261017T151833Z/.
The qualified producer20e689d24177672010a318a80c4d76f70315b347abd67010209bb30930077023
uses one runtime-owned scheduler. ComponentJobRuntime::create constructs it with
both coalescing flags true. The pump only borrows that scheduler, with no alternate
constructor or setter. advance_impl consumes root Return, invokes finish inside
the scheduler turn and returns Step.finished with the actual FailureKind.

The pump also contains an explicit Return finisher which discards a non-None
finish result. This second finisher is unreachable under its actual runtime
contract. The first regression armed allocation failure at cpp.scheduler.advance,
which is emitted after advance_with_effect, hence after result publication. Its
first task was fulfilled, not rejected. The test aborted before the intended
callback mismatch. Retain the failing executable/source/logs as an invalid fixture,
not proof of a live product defect or a blocker closure.

Correct the test by pre-admitting executable metadata and both roots, constructing
the pump, then injecting the next allocation before pumping a constant scalar root
with no allocating instructions or host effects. complete_producer constructs the
Task result in the fused scheduler Return path. Require actual Rejected/OutOfMemory
state, the matching terminal callback identity/kind, exact healthy peer result44,
and successful slot reuse. This is positive qualification of the existing owner;
its baseline is expected to pass. No production selector or hook is introduced.

## Mature comparison and selected design

.NET distinguishes completion from success: Task.IsCompleted includes success,
fault and cancellation. Official reference:
https://learn.microsoft.com/en-us/dotnet/api/system.threading.tasks.task.iscompleted

VJ already represents this distinction in FailureKind and Step.finished. Retain
that contract. Compare two designs: forwarding an actual finish result from the
pump would repair a hypothetical path while preserving an obsolete second owner;
removing its finish call makes the scheduler the sole reachable root settlement
owner. Select the latter. Unexpected Return is a protocol error, not another
completion strategy. Returning pump false is necessary: merely dropping the branch
would strand a Running scheduler slot with no queue entry.

Consolidate terminal diagnostic capture and notification into one private helper
for real Step and effect failures. Merge duplicate finished/failure arms, preserving
their behavior and actual FailureKind. Do not replace typed outcome with boolean
success. The pump publishes terminal observations; it never finishes returned roots.

## Boundaries and invariants before implementation

- Scheduler alone publishes results, settles Tasks and retires root frames/slots.
  No change to frames, Task store, tier contracts or isolated scheduler test APIs.
- A terminal Step publishes the original id and FailureKind unchanged. Job failure
  remains isolated: unrelated ready roots continue. It is not global pump failure.
- Unexpected explicit Return is a runtime/scheduler protocol error; report failure
  without fabricating a callback or calling finish. Outer existing lifecycle
  owners retain cleanup/cancellation responsibility. No alternate fallback driver.
- Capture the existing diagnostic before callbacks can mutate the caller error.
  Last-terminal storage retains its current scope, not a new per-job registry.
- Diagnostic/callback allocation can still throw. Existing product activation unwind
  guard faults the accepted operation; do not synthesize success on exceptions.
- Private notification helper owns no frame, native service, GC root or thread.
  Calls remain synchronous on the scheduler owner thread after settlement.
- Preserve generation identity and exactly one notification per settled root.
  Healthy result44 and later generation reuse are independent outcome oracles.

## Migration, failure modes and acceptance

Retain invalid fixture evidence. Establish a passing fused-path positive control on
the unmodified pump, then retire its unreachable Return finisher and consolidate
actual notifications. Public constructors, checked metadata, artifacts and scheduler
configuration do not change. No migration adapter or benchmark mode is required.

Run Fast/Safe product, database, GC, scheduler, cost-profile and prelude gates;
initializer CLI30, existing import CLI78, authority10, ordinary promotion6 and
services240 with retained final producer/source identities. Review C++ changes.
Require previous initializer, activation unwind and HTTP failure isolation tests.

Backend/automation benefit is one result settlement owner and consistent observable
outcomes. Agent benefit is an explicit runtime invariant instead of silent second
completion. Placement is shared job pump; no new language/platform feature.
Complexity falls by removing one obsolete completion branch. Numeric speedup remains
unknown; no live failure repair is claimed. Fixed progress denominators, original
historical reset blocker and the ban on new Node comparisons remain unchanged.
