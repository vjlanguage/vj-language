# VJ Runtime Superset: package list Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_list` package-tool boundary on 2026-08-31.

## Boundary

`pm_list` loads the project manifest and enumerates installed package
manifests under the project package directory. It is a C++ package-tool API,
not a VJ standard-library function, so no VM/native VJ fixture applies.

## Result representation

The public API returns `VJPackageListResult`:

- `value` is true for an empty package directory or a completed listing.
- `packages_listed` reports the number of installed manifests printed.
- `error` classifies invalid manager input, project-manifest loading failure,
  package-directory scanning failure, and installed-manifest loading failure.
- `message` carries the exact diagnostic and is null on success.

The CLI consumes the structured result and exits non-zero for listing setup or
scan failures. A failed scan is no longer reported as an empty package list.

## Verification

`zig build test-vjpm` passed 66/66 CLI tests, including invalid manager input,
missing project manifest, empty package directory, one installed package, and
the existing CLI list and `ls` alias paths. This does not close cancellation,
fatal-error expansion, or the aggregate P3-01 evidence gate.
