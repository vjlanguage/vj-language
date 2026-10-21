# Retry after synchronous tier preparation allocation failure

Status: Implemented and verified for synchronous catalog/native-emitter allocation failure. Full replacement correctness and lazy-plan/background recovery remain incomplete.

## Root cause and boundary

The generation's synchronous baseline and AOT preparation set a permanent attempt
bit before allocation. A caught allocation exception leaves that bit set although
no catalog was published. The typed-slot fallback remains correct, but recovery
cannot publish native code after resource pressure clears.

This is runtime-core work for backend and automation availability. It makes
failure recovery explicit and testable for agents. It adds no language feature,
package adapter, selector, or runtime owner.

## Design comparison and invariants

Keep structural compilation rejection terminal for this immutable generation.
Make allocation-exception preparation retryable by rolling back the attempt bit while
holding its existing mutex. AOT must first obtain its baseline prerequisite before
marking its own materialization attempt; pending or failed prerequisite admission
must not consume AOT eligibility. This follows the fallible-construction boundary
in [LLVM's Error/Expected design](https://www.llvm.org/docs/ProgrammersManual.html#fallible-constructors): a failed construction does not represent a
successfully constructed resource. A new general state machine is unnecessary
for this synchronous boundary; asynchronous task admission remains a separate,
unverified recovery scope.

The immutable checked program, code catalog identity, atomic publication and
retirement check remain authoritative. Existing compiler mutexes serialize the
attempt bits. No new lifetime or ownership is introduced. Publication occurs only
after complete construction, under the retirement mutex. Existing typed slots and
cursor remain the sole fallback. Retired generations never recover eligibility.

## Acceptance and migration

Reproduce a one-shot allocation failure using the existing test allocator before
changing production code. Verify baseline catalog and authenticated AOT native-emitter recovery on the
same generation, shared catalog identity, and retirement rejection in always-active
ReleaseFast and ReleaseSafe product checks. Build the ordinary product and run its
owner checks. Preserve failures and source identities in a unique evidence folder.
No new Node comparisons, full correctness claim or performance improvement claim.
Completed background futures and worker allocation failures require separate
investigation; this change does not certify those paths.

## Review boundary

Review identified a deeper prerequisite: function-plan construction caches its
own allocation failure as a terminal error. Resetting the tier attempt bit cannot
recover that state. This checkpoint verifies catalog allocation and native emitter
allocation with function plans already published; it does not claim recovery of
lazy function-plan construction, deferred body construction or background workers.
Changing those publishers requires proving partial builder mutation rollback at
their owning boundary. That confirmed gap is the next recovery investigation.

## Follow-up evidence

The prerequisite gap is addressed by [transactional lazy-plan recovery](vj-lazy-plan-allocation-retry-2026-10-14.md)
with failing-point/concurrent-reader evidence. Deferred-body and background-worker
recovery still require separate checks. Original checkpoint results remain historical.
