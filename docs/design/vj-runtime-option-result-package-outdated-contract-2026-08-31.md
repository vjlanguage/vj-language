# VJ Runtime Superset: outdated-package Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_outdated` package-tool boundary on 2026-08-31.

## Boundary

`pm_outdated` loads the project manifest and reports installed, wanted, and
latest versions for runtime and dev dependencies. Missing installed packages
or unavailable latest metadata remain reportable `unknown` states, not setup
failures. The API is a C++ package-tool boundary, not a VJ standard-library
function, so no VM/native VJ fixture applies.

## Result representation

The public API returns `VJPackageOutdatedResult`:

- `value` is true when the check completes, including an empty dependency set.
- `outdated_count` reports the number of outdated dependencies.
- `error` classifies invalid manager input and manifest loading failure.
- `message` carries the exact diagnostic and is null on success.

The CLI consumes the structured result and exits non-zero for setup failures.
No silent `void` failure path remains at `pm_outdated`.

## Verification

`zig build test-vjpm` passed 63/63 CLI tests, including the empty-dependency
check, invalid manager input, and missing-manifest negative coverage. This does
not close cancellation, fatal-error expansion, or the aggregate P3-01 evidence
gate.
