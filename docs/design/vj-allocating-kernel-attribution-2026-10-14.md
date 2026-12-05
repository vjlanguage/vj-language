# Allocating kernel attribution

Date: 2026-10-14. Status: implemented, reviewed and validated with five ordinary Blog rounds.

The current validated Blog profile records 937 allocating array-opcode handoffs
but zero array phase calls. Pending Effect completion has no kernel phase scope.
Instrument that exact owner boundary before comparing runtime or array storage
designs. Existing zero counts are incomplete attribution, not measured absence.

Use the existing optional cost-profile Scope after checked operation admission.
Map ArrayBuild to ArrayBuild, ArrayUpdate/ArrayAppend to ArrayUpdate, Literal to
Literal and String to StringHost. An ArrayUpdate phase therefore includes append.
The scope includes frame access, capacity inspection, execution and publication;
a collection request is an attempted completion, not a validated response or
successful allocation. Collection occurs outside this scope. Runtime cursor,
GC/root ownership, retry, error and cancellation behavior remain unchanged.
No new selectors or executors are introduced. Disabled diagnostics read no clock.
Sample period one records every scope with instrumented CPU and calibration;
these measurements are attribution only and never Node acceptance scores.

Backend/automation benefit is accurate allocation attribution. Placement is the
existing runtime diagnostic boundary; complexity is one optional scope. Verify
product and GC contracts, review the change, build the ordinary product and
acquire multiple complete 65-response/SQLite/shutdown diagnostics. Compare actual
phase coverage and inspect variation before choosing an execution/storage change.
Full performance acceptance remains unknown.

## Current result

Product Fast and independent Safe GC pass; the guarded product build passes.
C++ review reports no findings. Five ordinary source runs validate 65 complete
responses each, unchanged logical SQLite fixture and exit zero. All rounds have
637 ArrayBuild, 889 ArrayUpdate (including append), 1,876 Literal and 123 String
completion attempts. No collection executes in this fixture.

ArrayBuild inclusive instrumented CPU median is 0.195705 ms, range
0.193057–0.213643, sample SD 0.008352. ArrayUpdate median is 0.374037 ms,
range 0.367493–0.399487, SD 0.013192. Native median is 8.634354 ms and boundary
median 22.653703 ms. These scopes overlap, include profiling overhead and startup,
and are not additive or response CPU acceptance. No function CPU ranking is
available in sampling mode. The missing phase coverage is resolved. Duplicate
array-buffer copying is confirmed by source but its isolated cost remains unknown;
it is not established as the leading bottleneck.

The next execution-boundary candidate is rooted allocating-kernel completion:
native synchronous helpers currently accept bounded Literal allocation while
ArrayBuild/Update/Append always hand off. The existing bounded helper handles
all checked allocating plans and declines before execution when capacity is
insufficient. Compare this existing contract with the root cursor's lifetime,
capacity and retry semantics before extending it. Keep borrowed callees strict.

Evidence is retained in
[the attribution acquisition](../plan/evidence/allocating-kernel-attribution-20261014T114734Z/) (unavailable).
All startup and full performance metrics for the new binary are unknown. Previous
startup figures retain their earlier binary identity and are historical.
