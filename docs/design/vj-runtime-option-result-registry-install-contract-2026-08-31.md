# VJ Runtime Superset: registry package install Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the internal `registry_install_package` package
boundary on 2026-08-31.

## Boundary

`registry_install_package` selects an already staged package, an allowed local
cache entry, or a configured file-backed registry package, then installs it
under the project package directory. It is an internal C++ package-tool
boundary; public remote registry support remains unassigned, and no VM/native
VJ fixture applies.

## Result representation

The internal API returns `VJRegistryInstallResult`:

- `value` is true only when installation or compatible reuse succeeds.
- `version` carries the resolved package version on success.
- `error` distinguishes invalid input from a package unavailable in the
  shipped staged/cache/file-registry sources.
- `message` carries the package-manager diagnostic on failure.

All install, transitive-install, and update callers consume the structured
result. The resolved version is no longer passed through a nullable output
parameter, and callers do not interpret a bare boolean as both status and
version transport.

## Verification

`zig build test-vjpm` passed 66/66 CLI tests, including staged/file-registry
installation and update success paths, missing-registry failure, transitive
installation, and the package-manager failure propagation paths. This does
not close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
