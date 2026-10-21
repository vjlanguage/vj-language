# Actual tier execution attribution

Date: 2026-10-14. Status: implemented, reviewed and verified on current ordinary Blog acquisitions.

Current nativeRuns counts rooted native setup attempts, before acquiring a code
snapshot. JIT publication uses the baseline emitter and trace plans execute only
in the shared checked fallback loop. Publication events cannot prove execution
or optimization benefit. The next architecture decision requires actual use.

V8 describes separate feedback, baseline and optimizing compilation in
[Maglev](https://v8.dev/blog/maglev). Compare publication counts with recording
actual acquired-catalog entry and committed specialized instructions. Select the
latter as optional diagnostics on the existing ordinary execution path.

## Boundaries and invariants

- Record rooted native entry attempts only after acquiring a pinned catalog,
  immediately before run. Baseline, JIT and optimized catalog names identify
  routing, not code quality or completed responses. Failed run attempts count.
- Existing nativeRuns stays a setup count. Borrowed/helper native calls are outside
  the new rooted-entry scope and must not be inferred from its totals.
- Record trace instructions only after successful scalar, local transfer or
  admitted operation execution in the specialized trace loop. Failed operations,
  terminators, ordinary checked instructions and trace publication do not count.
- The existing profiler is scheduler-thread owned. Add fixed scalar counters,
  no worker writes, clocks, allocation, feedback changes or code selectors.
  Profile-disabled execution keeps the existing null check. ABI/artifact bytes
  and fallback, quantum, root, effect, cancellation and shutdown semantics stay.
- Additive JSON fields preserve existing v2/v3 readers. Output remains diagnostic
  and excludes performance scores; counts are not timings or response metrics.
- Verify exact counter serialization with always-active requirements; product
  Fast/Safe and ordinary Blog full response/database/shutdown acquisition verify
  instrumentation placement. Retain current identities and failures.

Runtime diagnostic placement supports agent attribution and repair for backend
services, at the cost of four fixed counters and enabled-profile increments.
Expected runtime improvement and Node ratios remain unknown. This does not
implement a distinct optimizer or prove full five-tier acceptance.


## Current ordinary execution evidence

Evidence: `../plan/evidence/tier-execution-attribution-20261014T141012Z/`.
Five 65-response rounds publish 14 JIT and two trace plans each. Their rooted
JIT entries are 4,055, 4,054, 4,056, 4,055 and 4,060; all trace instruction counts
are zero. A distinct long GC-policy acquisition validates 2,049 responses and
records 359,576 JIT entries, 8,444 baseline entries, 36 JIT publications and eight
trace publications, with zero trace instructions. Thirty-six functions have
repeated baseline-emitter events; event counts do not prove byte identity.

The current source establishes that compile_jit invokes the same emitter with
the same checked inputs. Native code executes first; the trace is consulted only
after handoff in the checked loop. Trace publication alone has therefore been
insufficient evidence of a coordinated optimization tier. This confirmed gap
changes the next action: integrate specialization into the native promotion/code
version boundary, with explicit cursor materialization and guarded fallback,
rather than tuning thresholds or maintaining a second identical baseline catalog.
The optimizing design remains pending and must define region entries, liveness,
root safepoints, host effects, quantum yields, retirement and artifact invalidation
before implementation. No distinct optimizing JIT or full five-tier acceptance
is claimed by this instrumentation checkpoint.

Fast/Safe product, owner, compiler-owner, middleware and Blog GA pass. Counter
serialization uses always-active requirements. Full status/body/header/database
and shutdown oracles pass for ordinary acquisitions. Startup evidence is separate;
all independent performance thresholds and Node ratios remain unknown.
