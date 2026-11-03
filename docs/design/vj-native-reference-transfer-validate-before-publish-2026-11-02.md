# Native Reference Transfer: Validate Before Publish

## Status

Implementation candidate. It is not an accepted performance result until the
same producer and workload pass correctness and matched measurements.

## Baseline and root cause

The ARM64 Blog API diagnostic (`T130`, producer
`f41c39715adafc8eb7f4dad01b22db8c87b541b6173e4beafde500bdec8a0496`) attributes
`114,361,256 ns` to native parameter transfer across its scoped observations.
The reference-bearing transfer validates each live reference and currently
copies every argument into a hidden destination staging region, then copies it
again into the callee payload. The second memory pass is redundant after all
validation has succeeded.

## Design

For authenticated reference-bearing calls, keep the existing checked plan and
reference validation. Validate every source value and reference edge before
writing any callee payload. If validation succeeds, copy the checked argument
ranges directly from the live caller frame to the unpublished callee payload,
then set all callee initialized bits as the final publication step. If any
preflight or reference check fails, publish no destination values and retain
the existing checked error/fallback behavior.

## Boundaries and invariants

- The immutable `NativeCallPlan`, caller/callee frame owners, shape proof, and
  parameter offsets remain the authority for transfer.
- The caller frame remains live and rooted through validation and copying.
- The destination frame remains unpublished: its initialized bits are clear
  until every copy has completed.
- Reference validation remains per leaf and occurs before destination writes.
- The validator contract is noncollecting and non-reentrant. The frame owner
  remains busy during the transfer, so collection, suspension, job switching,
  and concurrent frame mutation cannot occur between validation and copying.
- Caller and callee occupy distinct live frame records. Transfer ranges are
  copied only after all validation succeeds; initialized bits are published
  only after every range is copied.
- Invalid plans, malformed values, failed reference checks, or storage-owner
  mismatches do not authorize this path; existing checked transfer/fallback
  remains in force.
- Cancellation, host effects, shutdown, GC ownership, and deoptimization are
  outside this synchronous transfer and do not change.

## Failure and lifetime behavior

Validation failure leaves all destination initialized bits clear; the callee
is retired by the existing caller boundary. No temporary validated token
escapes the synchronous callback. Caller values stay rooted until the callback
returns. A stale generation cannot use the plan because the existing body,
frame, and authenticated-plan checks remain required.

## Acceptance

1. Build and run the owning component-product and component-scheduler tests.
2. Run source/program/AOT service correctness with reference-bearing Blog and
   Express inputs, including GC stress and unchanged side-effect checks.
3. Reconcile tier counters and verify checked fallback on rejected transfers.
4. Measure the same ARM64 producer/workload before and after with multiple
   rounds; compare transfer CPU and application p95 with uncertainty. Keep
   Node.js ratios unknown until the full replacement correctness gate permits
   a matched Node acquisition.
5. Revert the implementation if measurements do not establish a bounded gain
   or correctness exposes a regression.

The canonical overall progress remains fixed at 83.06% under
`fixed-seven-workstream-GA-follow-up-rubric`; this scoped optimization does not
change that denominator or score.
