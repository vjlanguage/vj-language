# Unified tier admission without environment-selected execution modes

Date: 2026-10-18. Status: invariants before implementation.

## Baseline and attribution

The ordinary ComponentJobRuntime::bind path reads VJ_COMPONENT_TIER_POLICY and
passes PromotionPolicy into the one checked tier owner. The typed-slot setting
prevents enablement; native-baseline suppresses JIT/trace and tiered-jit suppresses
trace. Defaults share a runtime, but process environment still selects permanent
execution ceilings. This violates the required ordinary coordinated-tier path.
Existing evidence producer350d52e0078c0bb5113c0607e82471c07d1d517b2304c6c27cd19224c0075ba9
remains historical after an implementation change. No numeric cost is attributed
to a branch or claimed before equivalent performance acceptance.

V8 Sparkplug reuses interpreted frames and checked bytecode to lower compilation
cost while enabling transitions: https://v8.dev/blog/sparkplug . Maglev occupies
another feedback-driven tier in that pipeline: https://v8.dev/blog/maglev .
These sources motivate a coordinated default pipeline, not a claim that V8 has no
diagnostic flags. VJ chooses no execution-ceiling selector for this contract.

## Design alternatives and selected boundary

Keeping only the environment parser, hiding it in another loader, or retaining
public policy values exclusively for tests all preserve a second eligibility axis.
Remove the parser, policy type/state, create argument and allows_* branches.
Keep admission, publication, hotness and retirement as the actual state machine.
AOT remains an explicit authenticated package property, not a runtime selection.
Diagnostic profiles observe actual tiers without forcing or restricting them.

## Invariants, lifetimes, concurrency and failure modes

- A freshly bound owner cannot execute native code during initializer effects.
  Successful initializers enable the same checked generation once.
- Native baseline8, JIT64, trace256 feedback and work quantum4096 are unchanged.
  No warmup, synthetic hot samples or forced compilation enters the product.
- Missing/unprofitable/failed optional code retains the same typed cursor/frame,
  roots, value layout, scheduler and effects. Retirement wins over publication.
- Worker quotas, publication locks, shared catalog pinning and destruction drain
  stay unchanged. No new lifetime, thread, scheduler, fallback cache or adapter.
- Source, checked program and AOT share admission. AOT's already-built catalog is
  eligible immediately after initialization; ordinary code still needs feedback.
- Environment may contain obsolete names but runtime never reads them. No alias,
  compatibility parser, warning branch, replacement flag or public ceiling API.
- Direct low-level tests can hold an owner cold, provide a native catalog or omit
  tiers when exercising a representation. These are actual admission states,
  not a production execution policy. GC native testing stays below JIT hotness.
- Remove benchmark metadata and correctness-script branches that claim a selected
  policy. Do not run those historical benchmark paths or any Node comparison.

## Acceptance and migration

Before production edits, add a maintained runtime/session test with each obsolete
value (and unknown/empty/unset values): real initializer and root effects execute
once, post-initialization enablement and all feedback candidates remain available;
AOT can use its cold catalog; retirement still disables it. Preserve failing
baseline. Restore test environment through RAII on normal return and exception unwinding;
a failed maintained assertion terminates the isolated test process.
Remove the native-only policy from GC tests without changing their actual root
and native execution checks; their feedback remains below optimizing thresholds.
Retain existing cold AOT, optional compile/OOM/retry, GC, cursor fallback and
retirement tests. Run guarded Fast/Safe prelude/product/database/GC/scheduler/profile
checks and fresh ordinary source/program/AOT application and promotion gates.
Retain producer/source/artifact identities and do not inherit previous passes.

Backend/automation benefit is consistent ordinary behavior regardless of shell
or shared environment file. Agent benefit is fewer implicit eligibility states.
Placement is core tier/runtime admission, with removal of stale tooling controls.
Complexity decreases; numeric startup/runtime improvement remains unknown.
Original G8/R4/I4/C12/P6 populations stay fixed. This alone cannot accept complete
five-tier transitions, legacy retirement or full replacement correctness.

## Qualification update

Implemented and verified in the declared scope. See the
[current audit](../plan/vj-final-goal-audit-2026-10-18-unified-tiers.md) for producer,
failed baseline, fresh Fast/Safe, actual service/promotion evidence and remaining
final-goal gaps. All obsolete environment states are ignored by product admission;
there is no replacement control. This is not full five-tier or performance acceptance.
