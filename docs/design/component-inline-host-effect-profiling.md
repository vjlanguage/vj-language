# Component Inline Host Effect Profiling

## Purpose

The component cost profile records caller-thread CPU time for completed inline
host effects by compiler host identity. The measurement is diagnostic-only and
excluded from performance scores.

## Boundary and invariants

- `ComponentJobFrames` owns the scopes for rooted native helpers, native machine
  helpers, and checked execution. Only `Completed` commits a record; an
  unsupported or failed attempt is discarded and follows its existing route.
- A direct `CALL_HOST` uses its admitted compiler host identity. An indirect
  call without an identity at this boundary is attributed to `unattributed`.
- The scope runs on the component owner thread and does not retain frames,
  values, or GC roots. It does not cross async, cancellation, publication, or
  shutdown boundaries.
- Async worker time is excluded. SQLite has separate `SqliteCostProfile`
  accounting. Inline values overlap enclosing scopes and cannot be summed with
  them.
- Disabled profiling performs no clock reads. Counter-only and sampled modes
  are represented in the serialized profile.

## Failure and fallback behavior

The profile's clock and counter overflow checks remain authoritative.
Profiling does not change `ComponentInlineHostResult`: `Unsupported` keeps its
scheduler fallback, `Failed` keeps its error path, and `Completed` advances at
the same checked cursor. An invalid profile clock or owner thread is a
diagnostic failure.

## Acceptance

- [`inline_host_effects`](../../tests/doctest/engine/component_cost_profile_test.cpp)
  verifies committed, discarded, unattributed, and caller-time records with a
  deterministic clock. [`check_vj_service_correctness.py`](../../scripts/checks/product/check_vj_service_correctness.py)
  validates supported schemas and the presence of `inlineHostEffects` while
  preserving route response checks.

No maintained assertion was found for the proposed per-response `/health`
identity counts; the service checker validates response contracts, not inline
host counts. No performance gain is claimed from these diagnostics. A future
optimization requires a separate uninstrumented ARM64 cohort.
