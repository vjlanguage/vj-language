# Admitted Native Kernel Identity Fast Path (2026-10-28)

## Root cause

The native operation/helper profile identified repeated program, function,
operation, frame-layout, and reference-owner identity checks inside the
aggregate executor. The same immutable identities had already been
authenticated by `ComponentJobFrames` before it entered the private admitted
kernel API. The checks were therefore duplicated on every admitted operation.

## Decision

Keep the full defensive identity proof for ordinary aggregate callers. Skip
only that repeated proof when `trusted_admitted` is reached through the private
`ComponentAdmittedExecutionKey` path. The checked operation owner remains the
only code that can construct the capability and invoke the admitted API.

## Invariants and fallback

- The checked program, operation table, frame layout, and reference owner are
  authenticated before native entry and remain immutable for the activation.
- Admitted slot reads and publishes still validate initialization, canonical
  ranges, shared-cell ownership, and reference publication.
- Host effects, allocation capacity, GC safepoints, cancellation, cursor
  handoff, and deoptimization boundaries are unchanged.
- Any failed admitted kernel operation returns failure to the existing checked
  fallback; no alternate runtime or value model is introduced.
- Non-admitted callers retain all prior identity and owner checks.

## Verification

Guarded local ARM64 Debug and ReleaseFast builds and tests passed:

```text
scripts/maintenance/vj_build.sh -Doptimize=Debug -- test
EXIT_CODE=0
scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast -- test
EXIT_CODE=0
```

This is a hot-path ownership change, not a benchmark result. Matched release
workload measurements remain pending and Node.js ratios remain unknown.

Verification producer SHA256 (ReleaseFast):

```text
15b2b8d17904adf0e3434fd7585f6ac7ff5d3d0db1ba506b13de6a84439c4a59
```
