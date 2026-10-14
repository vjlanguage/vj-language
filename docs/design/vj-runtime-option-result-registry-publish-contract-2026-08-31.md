# VJ Runtime Superset: registry publish Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the low-level `registry_publish_package` boundary on
2026-08-31.

## Boundary

`registry_publish_package` copies a package source tree into a file-backed
registry and writes the VJ and npm manifests. It is a C++ package-tool API, not
a VJ standard-library function, so no VM/native VJ fixture applies. The
focused file-backed registry is the only shipped publish lane; a public
registry endpoint remains unassigned.

## Result representation

The public API returns `VJRegistryPublishResult`:

- `value` is true only after the complete source and manifest publication
  succeeds.
- `error` classifies invalid arguments, unsupported registries, registry or
  package directory failures, existing-package removal, source copying,
  manifest saving, and a missing main file.
- `message` carries the exact diagnostic and is null on success.

The result invariant is `value == (error == VJRegistryPublishError::NONE)`. The
`pm_publish` wrapper propagates this diagnostic through its own structured
publish result; no nullable or boolean compatibility path remains at the
low-level registry boundary.

## Verification

`zig build test-vjpm` passed 61/61 CLI tests, including file-registry publish
and install round-trip and invalid-argument coverage. This does not close the
unassigned public registry, cancellation, fatal-error expansion, or the
aggregate P3-01 evidence gate.
