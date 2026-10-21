# Final-goal audit: scheduler yield reaches the host

Observation: 2026-10-18 Asia/Singapore. Overall RED. Full goal remains active.
Producer: 350d52e0078c0bb5113c0607e82471c07d1d517b2304c6c27cd19224c0075ba9.
Cohort: docs/plan/evidence/http-compute-cancellation-20261017T161055Z/.
No Node.js comparison or numeric performance acceptance was performed.

## Original requirements and fixed indicators

| Final condition | State | Evidence / remaining gap |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Maintained owner check passes; exhaustive transitive retirement audit missing. |
| 2. Express/Blog shared package/runtime | Scoped integration pass | Fresh ordinary source/program/AOT services validate 240 responses and declared effects. |
| 3. Five coordinated mechanisms | Unproven | Current real computation observes typed/native/JIT/trace and AOT under shared scheduling; full transition/failure/fallback matrix remains incomplete. |
| 4. Semantic packages/artifacts/invalidation | Unproven | Current source/package/promotion/import and incompatible-producer checks pass; complete semantic and invalidation matrices remain incomplete. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failed acquisition remains open | Fresh C12 and nine new computation lifecycle cases pass. Original missing-reset acknowledgement has no unique attributed cause. |
| 6. Source-cold and artifact startup | Unproven | No accepted equivalent acquisitions. |
| 7. Throughput/p95/CPU/memory | Unproven | Every independent performance category remains unknown. |
| 8. Complete current equivalent evidence | Unproven | Current scoped evidence authenticated; full requirement-wide coverage missing. |

G remains 1 scoped pass, 1 historical failure, 6 unproven. Fresh R4/I4/C12 pass.
B remains 1 open observation; P0 accepted/P6 unknown. The newly discovered and
repaired starvation defect was confirmed within this cohort, not an open row in
the preceding published checkpoint. Do not invent a published B2-to-B1 delta.
Total remaining defects, duration and overall completion percentage are unknown.

## Original reset attribution boundary

The original source acquisition has an admitted request and parked database Job,
but no reset timestamps or request-completion witness. Earlier retained historical
replay proves that an expired pending snapshot can produce the same missing-abort
symptom. It does not uniquely attribute the original source observation. This
turn does not relabel that historical case as a proved propagation defect or close
it with passing retries. It remains the open blocker.

## New confirmed root and correction

A real ordinary HTTP computation service validates a finite sum, starts a large
input-driven computation, and observes function-specific JIT publication. The next
independent health request times out. Cleanup ultimately requires SIGKILL; the
retained trace repeatedly advances the scheduler without admitting that health
request. Because forced termination prevents the profile flush, baseline actual
JIT instruction execution is not independently established by publication alone.
The baseline is source-result.json and source/ in this cohort.

The scheduler charges its quantum and requeues Yield at the ready tail. The pump
then breaks only its inner loop and immediately pops more ready work forever.
A still-runnable computation therefore prevents the outer pump from returning to
HostLoop. Renewing a quantum in that drain loop defeats host I/O fairness even
when interpreter/native/trace budgeting itself is correct.

Before implementation, the design compared host-loop iteration boundaries using
official libuv/Node documentation and recorded ownership, failure, root, wake and
migration invariants in docs/design/vj-pump-host-yield-2026-10-18.md.
The common pump now returns optional Turn::Complete/Turn::Yielded; null represents
failure. On Yield the scheduler already owns the queued exact slot, so the pump
returns without requeue, resubmit, effect replay or terminal publication. The HTTP
driver posts one existing asynchronous wake and returns to the reactor. Its later
turn resumes the same cursor/roots. Synchronous product/initializer drivers already
repeat until their own terminal callback. No scheduler/value/package/GC format,
worker runtime, policy selector, duplicated ready cache or adapter is added.

A maintained pre-fix regression submits a long root and an independent peer, then
pumps quantum 1. baseline-final fails first && terminals.empty() on unchanged pump
and coordinator code. The corrected pump returns Yielded before either terminal,
lets peer 7 finish first, cancels the still-live long root, and later completes a
normal finite invocation with result 1000. Both Fast/Safe include the final marker.
Earlier baseline-product API compile and baseline-corrected unreachable-spin
fixture failures are retained; neither is product defect proof.

## Shutdown semantics and evidence corrections

The first maintained checker used unsupported --emit aot; computation-final retains
that tool failure before any observations. Correct product CLI is --emit program
with --aot for the AOT package. No runtime behavior was changed to accommodate it.

computation-final-v2 validates source cancellation but then expects SIGTERM to
cancel a connected billion-step request immediately. That expectation conflicts
with the selected graceful shutdown contract and current coordinator: stop new
admission, retain existing requests/outputs until completion or client abort, then
settle the serve Task and source continuation. The timeout is retained as an
invalid acceptance assumption, not an additional runtime defect. No timeout was
increased and no shutdown policy was weakened or replaced.

Final computation-final-v3 expands the obligations to three cases per lane:
ordinary client cancellation; SIGTERM with active computation then client abort;
and SIGTERM with active finite computation whose complete response must survive.
Listener refusal is observed after SIGTERM; raw admission/publication precede the
signal, and the exact completion/abort ordering is authenticated. All processes
exit 0 without force. This respects existing graceful drain and tests cancellation
separately. It does not prove bounded shutdown for an indefinitely connected
nonterminating request; no such new policy is selected here.

Python review found and corrected a deadline bypass on continuous trace, coercive
raw witness equality, missing lane/artifact provenance and incomplete consumed
response/effect binding. Final waits are bounded per iteration; raw witnesses use
strict type-sensitive equality; the existing lane/profile verifier authenticates
source admission or artifact/native-image loading; generated packages are hashed
and stable; every consumed response and effect is revalidated and hashed. Partial
trace tails and buffered terminal events after clean exit are preserved. Twelve
false-positive/lifecycle oracle tests pass; final C++/Python review has no findings.

## Fresh scoped qualification

- fast.json and safe.json: guarded prelude/product/database/GC/scheduler/profile
  suites pass. Distinct Fast/Safe builds are not confused with one CLI executable.
- computation-command-v3.json and computation-final-v3/acceptance.json: all nine
  source/program/AOT × cancel/drainAbort/drainComplete cases pass; 42 responses
  validate status, JSON body, content-type, input identity and required output
  effects. Cancelled requests contribute zero. Each process proves actual target
  JIT (source/program) or packaged optimized (AOT) instructions; trace work is also
  observed. Nine unique PIDs bind raw evidence. Completion preserves the exact
  10,000,000-input sum, while cancelled 1,000,000,000-input work has no finish effect.
- imports-command, initializers-command, authority-command and promotion-command:
  78, 30, 10 and six supporting CLI cases pass; owner.json passes.
- services-final: fresh ordinary scoped pass, 240 validated responses, three lanes.
  services-diagnostic: separate scoped pass, 240 validated responses and 12 process
  summaries. All four AOT service entries still execute packaged optimized work.
- application-input-delta.json: all 87 Express/Blog source/manifest inputs unchanged.
  The new correctness fixture is independent and does not replace these workloads.
- old-package-rejection: prior producer package rejects with exit 1 and empty
  stdout; this is not proof of complete artifact invalidation.
- computation-oracle-final: 12 tests pass; progress-tests and service-oracle-tests:
  13 each pass. Whitespace checks pass. Seventeen supplemental source inputs and
  the final producer are retained; failures are never overwritten.

The extra 42 computation responses and nine lifecycle observations stay separate
from the representative 240 responses, I4 entries and C12 cancellation nodes.
Checked-CFG budget/execution counters are not CPU machine instructions. Trace work
overlaps native/catalog work; columns must not be added. These acquisitions establish
bounded control handoff and observed correctness, not startup/throughput/p95/CPU/
memory improvements, reliability rates, or full five-tier/fallback correctness.
Backend/automation benefit is independent I/O and cancellation progress during
computation; agent benefit is an explicit typed yield outcome and reproducible
failure. Placement is the common runtime pump and its existing host driver.
One asynchronous wake per exhausted turn has unmeasured performance cost. Remaining
work includes the original reset attribution and complete correctness/ownership/
transition matrices before any new Node comparison.
