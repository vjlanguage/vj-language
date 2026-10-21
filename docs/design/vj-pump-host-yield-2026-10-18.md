# Preserve scheduler yield at the host-loop boundary

Status: design before implementation, 2026-10-18 Asia/Singapore.
Evidence: docs/plan/evidence/http-compute-cancellation-20261017T161055Z/.
Producer baseline: 419361a2db672454369ca7d43b89219bb44f24ced5be7446adcfc82a2c322c0b.

## Baseline and attribution

An ordinary source HTTP service validates a finite sum response, then accepts a
large input-driven computation. Function-specific JIT publication occurs while
that request is pending. An independent health request times out. Normal process
termination also fails; the retained exit is -9/forced=true. The trace continuously
records scheduler.advance and no next HTTP admission. It does not prove actual
JIT execution because forced termination prevents the final cost-profile flush.
This failure is independent of the original historical missing-reset observation;
its cause does not retroactively attribute that historical observation.

The scheduler correctly charges its quantum and requeues Yield at the tail.
ComponentJobPump ignores the host meaning of Yield, breaks only its inner loop,
and immediately repops the same runnable slot. Its outer drain never returns to
HostLoop while computation stays runnable. Per-frame/native budgeting cannot fix
an outer drain loop that repeatedly renews the same allowance.

## Mature implementation comparison and decision

libuv separates pending callbacks, I/O poll, checks and close callbacks into loop
iterations: https://docs.libuv.org/en/v1.x/design.html#the-i-o-loop . Node documents
bounded/partitioned event-loop work:
https://nodejs.org/learn/asynchronous-work/dont-block-the-event-loop . This is a
scheduling design reference, not a claim that arbitrary Node callbacks preempt.

Options: add an HTTP-only interpreter/native selector; lower native budgets while
still draining to idle; preserve the scheduler Yield across the common pump boundary.
Select the third. The first duplicates policy and the second cannot cure starvation.
Do not add a second event loop, worker runtime or cancellation protocol.

## Boundaries and invariants

- Pump returns an explicit successful turn outcome (Complete or Yielded), with
  failure represented separately. Complete means this pump call ended without a
  budget-yield handoff; it is not a claim that the entire program/service ended.
- On scheduler Yield, its slot is already queued at the tail. Return immediately
  without requeueing again, cancelling, resubmitting, replaying effects, retiring
  its frame, or publishing a terminal outcome.
- HTTP coordinator requests one asynchronous native-loop wake for a yielded turn,
  then returns. The reactor gets I/O/signal/close processing before later driving
  another pump turn. Existing timer/native wake and coalescing remain intact.
- Synchronous product/initializer drivers already loop until their own root has a
  terminal callback; they continue across yielded turns using the same pump.
- Same checked cursor, native/trace quota, task/scope ownership, root enumeration,
  host effects, OOM/failure propagation and shutdown protocol apply to every tier.
  No new mutable ready-state cache, allocation, worker, selector or artifact mode.
- Returning Yielded is a quiescent boundary: busy guards are released, roots stay
  published, collection/cancellation are legal. Normal HTTP finish/cancel remains
  the only owner that retires its request. Invalid Return remains a hard protocol
  failure; this repair does not revive the removed second terminal finisher.
- Initial migration is internal return-type/caller update; no public package,
  artifact format or external value-model migration. No compatibility adapter.

## Acceptance before closure

Add a deterministic maintained product regression before the pump edit: submit
long and independent synchronous roots, pump with quantum 1 and prove the call
returns before either root terminates, then independent progress and exact cancel
of the still-live long root. Baseline must fail that assertion. Verify normal
product execution can still finish the same finite loop across multiple turns.

The actual HTTP computation workload must then pass source/program/AOT: validate
finite input/status/body/headers, observe pending promoted computation, serve an
independent request before reset, observe the exact abort id, serve health after,
retain no completed-work side effect for the cancelled input, prove actual target
native execution from final profile data, and shut down without force. Cancelled
requests count zero. Also qualify shutdown with computation still pending.
Retain failures and avoid full-trace reparsing in acquisition polling. Pass current
guarded Fast/Safe and complete ordinary representative services separately.

Backend/automation benefit is cancellation, shutdown and independent I/O progress
under language computation. Agent verification gains a typed yield boundary and
failure proof rather than relying on timeout increases. Placement is common runtime
pump plus HTTP host driver; complexity is one outcome and one wake per exhausted
turn. Throughput/startup/CPU/memory improvement remains unknown. Full G/R/I/C/P
populations do not grow; the original historical blocker remains open.

## Shutdown-contract reconciliation before final acquisition

The first current computation cancel case passes. A subsequent test sent SIGTERM
while a billion-step request remained connected, then expected cancellation/exit
without the client aborting. It timed out and is retained in computation-final-v2.
That expectation conflicts with the selected graceful shutdown contract in
vj-cpp-product-shutdown-ownership-decision-2026-10-02.md and the current coordinator:
SIGTERM stops admission, preserves admitted work/response buffers, and waits for
completion or client abort before settling the service and source continuation.
This timeout does not establish another runtime failure.

Preserve that contract. Final acquisition has three cases per lane: ordinary
computation disconnect; SIGTERM with live computation followed by client abort;
and SIGTERM with a finite active computation whose complete status/body/headers
must still reach the client. Observe listener refusal after SIGTERM, exact raw
request terminal ordering, actual target native work, and clean exit. Both drain
cases are additional obligations; no timeout is increased or case counted as
passed merely because the process terminates. The original blocking pump baseline
remains a separate real failure: it could not serve independent HTTP or process
the signal at all. No runtime shutdown-policy change is made in this repair.

## Qualification update

Implemented and qualified for the declared host/workloads. Fresh Fast/Safe,
representative services and nine computation lifecycle observations pass. See
[the final audit](../plan/vj-final-goal-audit-2026-10-18-host-yield.md) for retained
failures, shutdown reconciliation, exact producer identity and remaining gaps.
No numeric performance acceptance or full-goal completion is claimed.
