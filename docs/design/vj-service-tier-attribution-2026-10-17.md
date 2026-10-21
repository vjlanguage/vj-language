# Actual tier attribution for representative services

Date: 2026-10-17. Status: implemented, reviewed and qualified; runtime unchanged.
Scope: evidence acquisition and validation; no runtime or application change.

## Confirmed evidence gap

The current service acquisition authenticates source/program/AOT admission and
validates complete declared HTTP/database/background/cancellation/shutdown cases.
Its tier evidence is only startup publication events. JIT/trace publication does
not prove that code ran. The existing single-invocation qualification does record
actual execution counters, but its small checked programs cannot establish tier
coverage for Express/Blog. Do not substitute it for representative workloads.

The baseline publication inventory is retained in the service-tier-attribution
cohort. It is not a profile or proof of a product optimizer defect. Application
source, data and business oracles stay identical for the diagnostic acquisition.

## Comparison and selected design

V8's built-in profiler is an explicitly enabled diagnostic on the normal execution
path and retains a log for analysis: https://v8.dev/docs/profile . Follow the same
separation of product execution and diagnostic acquisition. VJ already has a
scheduler-thread-owned cost profile with actual checked/native instruction counts,
rooted baseline/JIT/optimized catalog counters and committed trace instructions.

Compare another application driver with extending the maintained service gate.
Select the existing gate with an explicit --diagnostic-tiers acquisition flag.
It enables the existing cost profiler for each run process, not artifact builders,
and samples CPU phases at period4096 while retaining exact execution counters.
No tier policy override, extra priming, workload reduction or execution selector.
The default gate retains its existing unprofiled behavior and makes no new claim
of actual tier coverage. The two acquisition modes remain explicitly identified.

## Boundaries and invariants

- The existing Process owner still owns launch, signals, waiting, forced-termination
  failure and output lifetime. Validate profiles only after successful process exit.
  Missing, truncated, duplicate-key or malformed profiles fail diagnostic acquisition.
- Retain the normalized actual environment, including trace/profile controls, in
  command.json. A unique evidence directory supplies a fresh profile output path.
- Bind schema v4, diagnostic exclusion, exact positive process id and admitted entry
  and function ids. Function ids must be unique; names are canonical UTF-8 hex.
  Strict nonnegative integer counters reject booleans/floats. Sparse counter-map
  keys must name admitted physical functions and use canonical decimal spelling.
- Per-function checked/native/run totals must equal the global counters for these
  bounded representative programs. Validate rooted catalog attempt sums and trace
  instruction sums independently. Catalog instruction/attempt counts identify
  routing, not optimizer benefit. Borrowed native callees are outside rooted scope.
- Report checked, rooted baseline/JIT/optimized and trace instruction observations
  separately. Trace instructions overlap native/catalog work and must not be added
  into a combined instruction total. Publication or attempts without committed
  instructions cannot produce an observed execution status.
- Zero means not observed in this acquisition, not unimplemented or globally absent.
  Non-AOT lanes cannot prove package AOT execution. A diagnostic AOT lane must have
  actual optimized catalog instructions in at least one representative entry;
  image publication alone is insufficient. Cold entries may validly fall back.
- Raw profile, trace, command and exit hashes bind every observation. The complete
  acquisition binds source, binary, installed packages and generated artifacts.
  Reject a profile from another process; do not infer per-request or per-function
  fallback causality from aggregate totals. Timings remain diagnostic/excluded.
- Preserve every existing response/effect/lifecycle check and original historical
  reset blocker. G/R/I/C/B/P populations and all unknown P6 metrics are unchanged.
  No new Node comparisons. Full five-tier transitions/invalidation remain unproven.

## Placement, failure and acceptance

Backend/automation benefit is attribution on the actual service and shared runtime.
Agent benefit is preventing publication-only acceptance and identifying real checked
or native work before changing architecture. Placement is the product evidence tool;
complexity is one validator, one explicit diagnostic flag and retained summaries.
Numeric speedup is unknown. Runtime ABI, value/frame/GC/ownership/effect/cancellation
and shutdown contracts do not change. No compatibility adapter or second driver.

Write false-positive unit cases first: missing actual execution despite publication,
wrong process, duplicate/foreign function ids, malformed count shapes/types and
inconsistent totals. Establish the missing-validator failure before implementation.
Then run maintained oracle tests, acquire all three real service lanes with the
unchanged current producer and full workload, inspect actual per-function evidence,
and update the quantitative checkpoint. Review Python changes. Previous Fast/Safe
runtime results may be retained only for unchanged runtime/build inputs; distinguish
new diagnostic evidence from unprofiled correctness and performance acceptance.
