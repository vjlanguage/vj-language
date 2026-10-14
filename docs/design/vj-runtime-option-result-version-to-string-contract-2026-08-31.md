# VJ Runtime Superset: version to string Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `version_to_string` package boundary on
2026-08-31.

## Boundary

`version_to_string` formats a semantic version into arena-owned storage. It is
a C++ package API, not a VJ standard-library function, so no VJ VM/native
fixture applies to this slice.

## Result representation

The public API returns `VJVersionToStringResult`:

- `value` is the arena-owned string on success and null otherwise.
- `error` distinguishes invalid arguments, fixed-buffer format overflow, and
  arena allocation failure.
- `message` carries the static diagnostic and is null on success.

The formatting boundary checks `snprintf`'s required length before copying, so
a truncated fixed-buffer result cannot be treated as complete. Constraint
serialization consumes the structured version-format result and stops on its
failure.

## Verification

`zig build test-package` passed 46/46 tests, including simple and prerelease
success plus invalid version and arena arguments. `zig build test-vjpm` passed
67/67 CLI tests, covering constraint serialization and package-manager callers.
This does not close cancellation, fatal-error expansion, or the aggregate
P3-01 evidence gate.
