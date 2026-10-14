# VJ Runtime Superset: package dependency lookup Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `package_get_dependency` package boundary on
2026-08-31.

## Boundary

`package_get_dependency` searches runtime and development dependencies by an
exact name and length. It is a C++ package API, not a VJ standard-library
function, so no VM/native VJ fixture applies.

## Result representation

The public API returns `VJPackageDependencyLookupResult`:

- `value` is the package-owned dependency when a runtime or development
  dependency matches.
- `error` distinguishes invalid arguments from a valid lookup with no match.
- `message` carries the exact diagnostic and is null on a successful match.

## Verification

`zig build test-package` passed 39/39 tests, including runtime dependency
lookup, missing dependency, and invalid-package negative coverage. This does
not close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
