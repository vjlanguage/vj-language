# VJ Runtime Superset: registry metadata Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the internal `registry_fetch_metadata` package
boundary on 2026-08-31.

## Boundary

`registry_fetch_metadata` searches the installed package, permitted local cache,
and configured file-backed registry sources for package metadata. It is an
internal C++ package-tool boundary; public remote registry support remains
unassigned, and no VM/native VJ fixture applies.

## Result representation

The internal API returns `VJRegistryMetadataResult`:

- `value` is the arena-owned package metadata when a source provides a package
  satisfying the optional version constraint.
- `error` distinguishes invalid input, a package not found in configured
  sources, and a manifest that exists but cannot be loaded.
- `message` carries the exact load or lookup diagnostic.

The cache and file-registry paths apply the same version constraint as the
installed path. `pm_outdated` consumes `result.value`, so an unavailable latest
version remains an explicit unknown report rather than a fabricated version or
an execution failure.

## Verification

`zig build test-vjpm` passed 66/66 CLI tests, including empty-dependency
outdated success, staged/file-registry installation and update paths, and
missing-source failure propagation. This does not close cancellation,
fatal-error expansion, or the aggregate P3-01 evidence gate.
