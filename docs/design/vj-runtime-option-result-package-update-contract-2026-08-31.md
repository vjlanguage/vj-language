# VJ Runtime Superset: package update Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_update` package-tool boundary on 2026-08-31.

## Boundary

`pm_update` refreshes one named dependency or all dependencies, then regenerates
the lockfile when updates succeed. It is a C++ package-tool API, not a VJ
standard-library function, so this boundary has no VM/native VJ fixture. The
owning native CLI tests are the evidence source.

## Result representation

The public API returns `VJPackageUpdateResult`:

- `value` is true only when every requested update and lockfile operation
  succeeds.
- `error` classifies invalid input, manifest loading, a missing named package,
  dependency update failure, and lockfile create/graph/save failures.
- `message` carries the exact diagnostic and is null on success.

The result invariant is `value == (error == VJPackageUpdateError::NONE)`. A
failure in any dependency of an update-all operation is propagated as
`DEPENDENCY_UPDATE_FAILED`; the operation no longer reports success after
silently skipping a failed package. The CLI consumes the structured result
directly.

## Verification

`zig build test-vjpm` passed 59/59 CLI tests, including update-all/specific
package behavior and invalid manager/missing package negative cases. This does
not close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
