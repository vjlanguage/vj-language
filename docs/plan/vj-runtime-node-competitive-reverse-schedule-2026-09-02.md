# VJ Runtime Superset audit and reverse schedule

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Audit date:** 2026-09-03

**Baseline commit:** `71c8ba7d5`

**Status:** Active at P4-03 after P4-01 baseline default, P4-02 startup and
feedback slices, and the libhv to libuv evidence-credit audit

**Resumption target:** 2027-01-14

**Core engineering target:** 2027-04-08

**Committed completion target:** 2027-04-29

## Purpose

This document converts the active P0-P7 authority into a bounded serial
schedule. It does not change capability status and it is not acceptance
evidence. The active task order remains
[`vj-runtime-node-competitive-batch-tasks-2026-08-26.md`](vj-runtime-node-competitive-batch-tasks-2026-08-26.md),
and observed capability status remains in
[`vj-runtime-node-competitive-engine-matrix-2026-08-26.md`](vj-runtime-node-competitive-engine-matrix-2026-08-26.md).

The former higher-priority
[`vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md`](vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md)
owned the sole execution lane through B10. The migration is now closed for the
active macOS/Linux scope. Runtime Superset resumes from the earliest unfinished
task, P4-02 real feedback sampling, after mapping reusable migration evidence into
P5-P7; no
overlap is credited merely because the two plans mention the same subsystem.

The revised committed target assumes one uninterrupted execution lane after
the migration, no new scope, the current macOS acceptance host, and an
available Linux x86_64 clean-machine lane before P7. A date is never
substituted for implementation or evidence.

## Audit result

| Audit dimension | Observed state | Scheduling consequence |
|---|---|---|
| P0-P7 task groups | 34 total; 14 closed; 20 open | The program is past contract/artifact foundations but not near release closure |
| Active checklist children | 89 unchecked children from P3-04 through P7-04 | Estimate by acceptance contract, not by commit count |
| Engine matrix | 6 of 27 rows closed; 21 open | P4-P7 require broad product and release evidence |
| Earliest unfinished task | P4-03 continuous managed-value regions | P4-01 and the P4-02 startup, artifact, and feedback slices are closed by their focused evidence gates |
| P3-04 implementation | Effect carrier, selected stdlib owners, async diagnostics, listener rejection, pure-only tier admission, and aggregate VM/native evidence are complete | Closed by `f9c404bcc` and the active authority evidence record |
| P3-05 implementation | Task, HTTP, compiler-worker, startup-restore, exhaustive-match, snapshot-version, and aggregate VM/native slices are complete | Closed by the state-pattern aggregate gate and current authority evidence |
| P3-06 implementation | Trait/interface contracts, known-type specialization, plugin-boundary dispatch, direct-call lowering, and dispatch evidence are complete | Closed by `ace09b1f5`, `395de9f4e`, `c926685dd`, and the authority evidence gate |
| Baseline/JIT | Baseline code, OSR entries, feedback structures, frame ABI, and partial deopt paths exist | P4-03 remains an integration/productization task for continuous managed-value regions, not a greenfield compiler |
| Default tier | The VM baseline tier is default-on; `VJ_VM_NATIVE_TIER` remains opt-in | P4-01 is closed by combined source coverage, exact-PC/frame metadata, debugger evidence, `10215/10215` runtime tests, and the source cold-start budget gate |
| Managed HTTP path | Borrowed frame/sink path is real, but ordinary handlers still cross managed aggregate/generic boundaries | P4-03 is the largest P4 critical-path item |
| Async/scaling | Ownership contracts and worker primitives exist, but multi-worker VM/GC ownership and bounded backpressure remain open | P5 is a second architectural critical path |
| Platform evidence | Current host has about 213 GiB free and no stale Zig build; macOS is available | Resource pressure is not a current blocker |
| Linux/release evidence | Linux x86_64, clean install, randomized Node controls, and published-package closure remain required | Reserve P7 and contingency; record a real external blocker if the lane is unavailable |
| Worktree | Existing unrelated edits and an out-of-order P3-05 candidate are present | Stage and commit only the active contract; do not mix workstreams |

## Estimation model

The estimate uses effective engineering days, not elapsed shell time and not
historical commit velocity. One effective day includes implementation,
focused positive/negative tests, VM/native evidence, authority/matrix update,
and the independent commit required by the active contract.

| Phase | Effective days | Why |
|---|---:|---|
| Remaining P3 | 15 | Aggregate effect closure, state convergence, and trait/static-dispatch contracts |
| P4 | 28 | Default baseline, real feedback, continuous managed regions, OSR, deopt, profitability |
| P5 residual | 8 | Migration B06-B09 may supply transport lifecycle, cancellation, streaming, and pressure evidence; worker/VM ownership remains Runtime-owned |
| P6 residual | 5 | Migration B07-B10 may supply HTTP/Express compatibility evidence; framework/package gaps remain Runtime-owned |
| P7 residual | 5 | Migration B08-B10 may supply benchmark and clean-machine inputs; Runtime still owns its full final matrix and gap report |
| Risk reserve | 15 | Architecture falsification, evidence-credit rejection, cross-platform repairs, release/package reruns |
| **Total after migration** | **76** | **61 planned execution days plus 15 reserve days** |

The residual P5-P7 figures are provisional evidence credits, not task
closures. When migration B10 closes, re-audit every unchecked Runtime child
and matrix row. Rejected or missing evidence consumes the reserve or moves the
committed date. The 2027-04-29 committed target is the date to use for external
planning.

## Forward execution calendar after migration

| Ordered phase | Start | Required finish | Budget | Exit condition |
|---|---|---|---:|---|
| Remaining P3 | 2027-01-14 | 2027-02-03 | 15 days | P3-04 through P3-06 close in authority order with focused and aggregate VM/native evidence |
| P4 | 2027-02-04 | 2027-03-15 | 28 days | Default tier, real feedback, managed regions, OSR, deopt, and profitability close |
| P5 residual | 2027-03-16 | 2027-03-25 | 8 days | Every migration evidence credit is mapped; remaining ownership, continuation, and scaling gaps close |
| P6 residual | 2027-03-26 | 2027-04-01 | 5 days | HTTP/Express and clean package/tooling semantics close beyond migration coverage |
| P7 residual | 2027-04-02 | 2027-04-08 | 5 days | Controlled Runtime workload matrix, clean-machine gate, and final gap report close |
| Risk reserve | 2027-04-09 | 2027-04-29 | 15 days | Only failed acceptance reruns, architecture repairs, rejected evidence credits, and platform/release blockers |

## Reverse milestones from the committed date

| Must be true by | Milestone |
|---|---|
| 2027-04-29 | All P0-P7 children closed with final matrix and release evidence, including reserve |
| 2027-04-08 | P7-04 complete; no known Runtime implementation work remains |
| 2027-04-01 | P6 framework, ecosystem, and tooling semantics are closed |
| 2027-03-25 | P5 async ownership, scaling, streaming, and backpressure are closed |
| 2027-03-15 | P4 default tier, feedback, optimized regions, OSR, deopt, and profitability are closed |
| 2027-02-03 | P3 value/effect/state/trait foundation is closed |
| 2027-01-14 | Runtime Superset resumes at P3-04 after evidence-credit audit |
| 2027-01-13 | Higher-priority libhv to libuv migration reaches committed completion |

## Schedule control rules

1. Select the earliest unchecked child from the active P0-P7 authority.
2. Treat one independently closable contract as the minimum task. Mechanical
   siblings with the same owner, root cause, fixture, and evidence command are
   one task, not separate commits.
3. Do not use commit count as progress. Report closed checklist children,
   closed matrix rows, passing product gates, and remaining critical-path days.
4. A task may consume its phase budget but may not borrow acceptance evidence
   from a later phase.
5. When a task misses its finish by more than two effective days, re-estimate
   the critical path immediately; never recover the date by dropping tests.
6. A falsified architecture assumption triggers a new root-cause task inside
   the same ordered parent and consumes risk reserve.
7. Linux, package registry, clean-machine, or equivalent Node-control
   unavailability becomes a recorded external blocker only after local and
   container alternatives are exhausted.
8. Keep out-of-order work uncommitted or separately parked until its parent is
   the earliest active task.

## Immediate next action

The B10 evidence-credit audit is recorded in
`evidence/vj-runtime-b10-evidence-credit-2026-09-03.md`. P3-04 is closed by
the effect propagation implementation and its aggregate VM/native evidence.
P3-05 is closed by the state-pattern aggregate gate and its authority
evidence. P3-06 is closed by its authority evidence gate. P4-01 coverage and
exact-PC/frame-metadata children are closed, and the P4-02 startup and
real-handler feedback slices have focused evidence. The earliest unfinished
implementation owner is now P4-03 continuous Request/Response/JSON/database
managed-value lowering and recovery. Existing work remains subject to the
authority order and must not be credited against later product gates without
their required evidence.
