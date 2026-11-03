# HTTP cancellation tier attribution

## Problem and scope

The HTTP computation cancellation check authenticates the transport request,
process and action ordering. Its `total` tier counters are process-wide. The
finite request invokes the same function before the pending request, so those
counters cannot identify which request executed a tier. Publication is also
process-wide and is not an execution witness. The current acquisition must
remain incomplete until it supplies an independently verifiable binding.

## Candidate design, not yet implemented

Keep the ordinary runtime scheduler, tier selection and checked fallback. In
the correctness acquisition, run finite and invalid input checks in a separate
fresh service process. In the observed process, issue health requests and one
long `/work` request only; do not issue another call to `total` before process
retirement. Authenticate the checked input, the process, the complete request
sequence and the unique `work-started` marker. The fixture's admitted source
must establish that only the long work route can invoke `total` in that
process. Then the exact function's nonzero tier counters can be attributed to
that single activation without changing scheduling or adding a product selector.

For cancellation, require the exact request admission and abort, no completed
response or `work-finished` marker, a clean exit, and no subsequent work route.
For drain completion, require the validated full response and completion before
clean exit. Authenticate and retain both processes, their inputs, binaries,
artifact identities, response records and traces. Missing output, duplicated
markers, extra work calls, unrecognized traces, profile truncation, changed
inputs or an unclean exit make the attribution incomplete, never a pass.

This design does not by itself force or establish JIT execution: JIT and trace
are different tiers, and each requires its own nonzero exact-function counter.
If normal feedback selects trace instead of JIT, the JIT-specific case remains
unproven. AOT, source and checked-program lanes need independent evidence.
Cancellation and shutdown ordering, concurrent health handling, database
effects, GC roots and checked fallback retain their existing contracts.

## Required checks before acceptance

Add negative cases for earlier or concurrent work calls, missing or duplicated
markers, process identity mismatch, publication without execution, and trace
work misidentified as JIT. Run the existing lifecycle tests and real isolated
source/program/AOT acquisitions on each target without Node performance tests.
The full replacement gate remains open until its other requirements also pass.
