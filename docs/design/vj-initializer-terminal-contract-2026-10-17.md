# Initializer terminal contract

Date: 2026-10-17. Status: implemented and scoped qualification complete; full objective remains unproven.

## Baseline, attribution and mature comparison

Producer052530c06c1882c6efe082cef1c1eb2001593482d331c244771f66f39403f0c7
checks a global initializer calling assert(false,"INITIALIZER_FAILURE"), then
source/program/AOT runs all exit0 and execute main. A witness prints INIT_BEGIN
before the failed Assert, proving initialization is executed. The same Assert
in main exits1 with the diagnostic. Prior producer795652 reproduces the initializer
bug. Evidence is retained in the product-drive-owner initializer-failure-probe.
This is error-propagation attribution, not a runtime performance profile.

The scheduler reports a failed initializer root through ComponentJobPump::Terminal.
ComponentProductSession::ensure_initializers discards that FailureKind and accepts
any terminal job id. It subsequently publishes initialization-complete and starts
main. The scheduler correctly distinguishes a job failure from a failed pump;
turning every job rejection into a global pump failure would break HTTP request
isolation. Repair the product initializer boundary instead.

The JVM labels failed initialization erroneous and propagates abrupt completion:
https://docs.oracle.com/javase/specs/jvms/se24/html/jvms-5.html#jvms-5.5
Go runs package initialization before main and does not make main the recovery
owner for failed initialization:
https://go.dev/ref/spec#Program_initialization_and_execution

VJ selects a failed product session on initializer failure. Preserve the existing
scheduler terminal protocol and capture the root's diagnostic at notification,
rather than treating the pump's successful dispatch as initializer success.
Do not add a second executor, global sticky scheduler error, retry path or adapter.

## Boundaries and invariants before implementation

- Submit each initializer through the existing synchronous root API. Only a terminal
  event matching that submission id completes this initializer. Child jobs may
  progress but cannot complete a different root.
- Capture that root's FailureKind and diagnostic while its callback is active;
  later job callbacks or turns cannot replace the diagnostic. All callbacks execute
  synchronously on the product owner thread after pump construction.
- A pump failure, submission failure or non-None root failure returns initialization
  failure with initializer identity and the available diagnostic. The drive marks
  its session Faulted. Neither subsequent initializers nor main may begin.
- Only successful completion of every initializer sets initializers_done_ and emits
  the successful initialization event. Emit the failed initializer event on failure.
- A failed session rejects execute/submit retries; close remains available. Already
  performed earlier effects are not rolled back. This is an initialization order
  contract, not a transaction or a change to host effect semantics.
- Use existing scheduler/root/scope, GC, native host and tier owners. No new frame,
  memory/concurrency owner or deoptimization boundary is introduced. The pump must
  continue isolating unrelated job failures for its other clients.
- String storage holding the root diagnostic lives within the initializer drive.
  The captured external error reference stays live through every pump invocation.
  Preserve the existing allocation-failure propagation conventions; do not silently
  report successful initialization when a diagnostic cannot be retained.
- Source, checked artifacts and AOT all use this product owner and must agree.

## Acceptance and placement

First add a maintained product regression whose initializer fails but whose main
would succeed independently; prove the current product returns success incorrectly.
After the repair require failure with initializer attribution, no result, rejected
session retries and normal close. Retain normal initialization/order/retained result
coverage. Reacquire ordinary CLI failure and positive controls across source/program/AOT,
including no effects after failure, dependency initialization and success ordering.
Then run current Fast/Safe product/database/GC/scheduler/cost-profile/prelude suites,
existing CLI78, source-authority10, ordinary promotion6 and representative services240.

Backend/automation benefit: startup errors prevent execution on partial state.
Agent benefit: the failing initializer retains its diagnostic instead of silently
succeeding. Placement: product lifecycle owner, not language syntax or host wrappers.
Complexity: root-specific terminal observation and one failure publication path.
Expected numeric speedup remains unknown. Fixed G8/R4/I4/C12/P6 populations remain
unchanged. No Node comparison or full lifecycle acceptance follows from this fix.

## Exception-state correction before final implementation

The first fix passes Fast and all30 ordinary CLI checks. Review identifies a
remaining invariant gap: allocating a retained diagnostic or its initializer
prefix can throw before drive receives false, leaving phase New and permitting
re-execution. Add an allocation-free initialization-attempt guard that faults on
any failed return or unwinding and commits only after every initializer and final
success event complete. Preserve the typed exception rather than catching it as
success. This guard starts within ensure_initializers; pre-admission allocations
are a separate existing contract.

A deterministic regression uses the existing startup phase hook after session
creation. It arms the existing allocator only when scheduler.advance observes
the actual long INITIALIZER_FAILURE diagnostic. This reaches failure handling
inside initialization, rather than a guessed allocation budget before admission.
It does not claim to precede the first callback copy: fused effect dispatch may
have already observed failure inside advance. The long subsequent failure path
still requires allocation. Require bad_alloc propagation and exactly one
initialization-begin observation even after rejected execute/submit retries.
Use RAII hook removal and reset the test allocator before retries or close.
No production hook or selector is added.

Failure telemetry is subordinate to terminal state: normal reporting emits the
failed event, but allocation failure can prevent diagnostic formatting/publication.
Faulted state must still be established during unwinding and bad_alloc must still
propagate. The OOM regression verifies state and no re-execution, not delivery of
an allocation-dependent diagnostic event. Successful initialization telemetry must
never be emitted on that path.

## Qualification outcome

The final guard and root-specific propagation pass Fast/Safe suites, both C++
failure regressions, CLI30, existing CLI78, authority10, promotion6 and services240.
Seven initializer fixture inputs and87 application inputs match their baselines.
The initializer blocker is closed within this scope; see
`docs/plan/vj-final-goal-audit-2026-10-17-initializer-fix.md` for identities and limits.
No Node comparison or full-goal acceptance is claimed.
