# VJ Runtime Superset: package dependency add Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `package_add_dependency` package boundary on
2026-08-31.

## Boundary

`package_add_dependency` appends a dependency to the runtime, development, or
peer dependency array owned by a package arena. It is a C++ package API, not a
VJ standard-library surface, so no VM/native VJ fixture applies to this slice.

## Result representation

The public API returns `VJPackageDependencyAddResult`:

- `value` is true only after the dependency array has been expanded and the
  dependency copied.
- `error` distinguishes invalid package/dependency/arena input from dependency
  list allocation failure.
- `message` is the exact failure description and is null on success.

The manifest parser and `pm_add` consume `result.value`; no bare boolean
failure sentinel remains at this boundary.

## Verification

`zig build test-package` passed 39/39 tests, including runtime and development
dependency addition, invalid-argument rejection, and dependency lookup.
`zig build test-vjpm` passed 67/67 CLI tests, including package-add success and
failure propagation. This closes only the dependency-add boundary; cancellation,
fatal-error expansion, and the aggregate P3-01 evidence gate remain open.
