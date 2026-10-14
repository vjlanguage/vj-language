# VJ Runtime Superset: version constraint to string Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `version_constraint_to_string` package boundary
on 2026-08-31.

## Boundary

`version_constraint_to_string` formats one constraint and its optional AND
chain into arena-owned storage. It is a C++ package API, not a VJ
standard-library function, so no VJ VM/native fixture applies to this slice.

## Result representation

The public API returns `VJVersionConstraintToStringResult`:

- `value` is the arena-owned string on success and null otherwise.
- `error` distinguishes invalid arguments, unknown or oversized constraint
  formatting, and arena allocation failure.
- `message` carries the static diagnostic and is null on success.

Recursive formatting propagates child results and checks every bounded
`snprintf` length before copying. Manifest saving consumes the result and
returns `CONSTRAINT_FORMAT_FAILED`; it no longer substitutes a wildcard for a
failed dependency constraint.

## Verification

`zig build test-package` passed 47/47 tests, including constraint formatting,
invalid arguments, and unknown operators. `zig build test-vjpm` passed 67/67
CLI tests, covering manifest and package-add callers. This does not close
cancellation, fatal-error expansion, or the aggregate P3-01 evidence gate.
