# VJ Runtime Superset: package publish Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_publish` package-tool boundary on 2026-08-31.

## Boundary

`pm_publish` loads the current project and publishes it through the configured
file-backed registry lane. A shipped public registry remains unassigned by the
existing Stage 9 contract; this slice does not claim one. The API is a C++
package-tool boundary, not a VJ standard-library function, so no VM/native VJ
fixture applies. The owning native package and CLI tests are the evidence
sources.

## Result representation

The public API returns `VJPackagePublishResult`:

- `value` is true only after the package is published successfully.
- `error` classifies invalid manager input, manifest loading, an unconfigured
  registry, and publish failure.
- `message` carries the exact diagnostic and is null on success.

The result invariant is `value == (error == VJPackagePublishError::NONE)`. The
CLI consumes the structured result directly, with no nullable or boolean
compatibility path at the `pm_publish` boundary.

## Verification

`zig build test-vjpm` passed 60/60 CLI tests, including file-registry publish
and install round-trip, invalid manager input, and the unconfigured-registry
negative case. This does not close the unassigned public registry, cancellation,
fatal-error expansion, or the aggregate P3-01 evidence gate.
