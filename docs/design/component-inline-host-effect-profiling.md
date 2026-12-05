# Component Inline Host Effect Profiling

## Purpose

The component runtime can complete authenticated host calls directly inside a
checked frame turn. Existing phase timing surrounds scheduler-mediated effects
and therefore does not measure the completed inline calls. The component cost
profile records caller-thread CPU time for completed effects by compiler host
identity.

This is diagnostic accounting only. It does not change host dispatch or the
program result.

## Boundary and invariants

- `ComponentJobFrames` is the accounting owner for rooted native helper calls,
  native machine host helpers, and typed checked execution. Each path creates
  one RAII `InlineHostEffect` around its existing `try_execute_inline` call.
- The measurement starts immediately before that call and is committed only
  when it returns `Completed`. `Unsupported`, `Failed`, or an exception records
  no completed inline effect; existing fallback, error, and checked-cursor paths
  remain unchanged.
- A direct `CALL_HOST` uses its admitted compiler host identity. An indirect
  call without an identity at this boundary is attributed to `unattributed`;
  source names and user-provided aliases never determine the identity.
- The scope lives on the component runtime owner thread. It retains no frame,
  value, or GC root and does not cross an await, cancellation, publication, or
  shutdown boundary.
- The value is caller-thread CPU for the inline operation. Work on an async
  worker is excluded; SQLite execution continues to be measured by
  `SqliteCostProfile`. Inline values overlap enclosing native and phase scopes
  and must not be added to them.
- With cost profiling disabled, the scope performs no clock reads or writes.
  Profiling results are diagnostic and excluded from performance scores.

## Failure and fallback behavior

The profile's existing clock and counter overflow checks remain authoritative.
Profiling does not change `ComponentInlineHostResult`: `Unsupported` continues
to the current scheduler fallback, `Failed` retains its existing error path,
and `Completed` continues at the same checked cursor. An invalid profile clock
or owner thread remains a diagnostic failure, not a language-level effect.

## Acceptance

- Unit coverage verifies completed, discarded, unattributed, and sampled
  inline-effect records with a deterministic clock.
- Current ARM64 source/program/AOT service checks must emit the current profile
  schema and an `inlineHostEffects` object while preserving response contracts
  and shutdown.
- For VJ Blog `/health`, direct identity counts must reconcile with four
  `FsIsDirectory`, two `DbQuery`, and one `JsonStringifyValue` per validated
  response, allowing separately identified startup/readiness calls.
- The profile must remain diagnostic-only. An uninstrumented ARM64 cohort is
  required after any subsequent optimization before claiming a latency gain.
