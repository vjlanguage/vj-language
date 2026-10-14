# VJ Runtime Superset: package installation Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_install` package-tool boundary on 2026-08-31.

## Boundary

`pm_install` loads the project manifest and optional lockfile, validates frozen
state, runs package lifecycle hooks, installs dependencies, and writes the
resulting lockfile. It is a C++ package-tool API, not a VJ standard-library
function, so this boundary has no VM/native VJ fixture. The owning native
package and CLI tests are the evidence sources.

## Result representation

The public API returns `VJPackageInstallResult`:

- `value` is true only on complete success and false on every failure.
- `error` classifies invalid input, manifest/lockfile loading, frozen-lockfile
  failures, lifecycle failures, dependency installation, lockfile creation or
  graph collection, lockfile saving, and postinstall failures.
- `message` carries the existing stable package-manager diagnostic and is null
  on success.

The result invariant is `value == (error == VJPackageInstallError::NONE)`.
The manifest and lockfile structured results are propagated at this boundary,
and lockfile-save diagnostics remain intact. The CLI consumes the structured
result directly. `pm_add` consumes only the success value because its own
operation contract remains a separate boundary.

## Verification

`zig build test-vjpm` passed 56/56 CLI tests, including successful installation,
invalid manager input, missing manifest, malformed manifest, frozen-lockfile
failure, registry failure, and lifecycle/install command coverage.
`zig build test-package` passed 39/39 package tests, including transitive
dependency and lockfile graph behavior. This does not close cancellation,
fatal-error expansion, or the aggregate P3-01 evidence gate.
