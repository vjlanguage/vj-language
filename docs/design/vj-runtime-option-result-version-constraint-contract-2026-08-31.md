# VJ Runtime Superset: version constraint parse Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `version_constraint_parse` package boundary on
2026-08-31.

## Boundary

`version_constraint_parse` parses one version constraint and an optional
space-separated AND chain. It is a C++ package API, not a VJ standard-library
function, so no VJ VM/native fixture applies to this slice.

## Result representation

The public API returns `VJVersionConstraintParseResult`:

- `value` is non-null only on success.
- `error` distinguishes invalid arguments, invalid constraint syntax, and
  arena allocation failure.
- `message` carries the static diagnostic and is null on success.

Recursive constraint parsing propagates the child result instead of returning a
partially linked constraint chain. Manifest dependency parsing and `pm_add`
consume the structured result; `pm_add` preserves its existing public error
categories while distinguishing parse from allocation failure internally.

## Verification

`zig build test-package` passed 45/45 tests, including exact, operator, star,
compound, invalid-argument, missing-version, and invalid-compound cases.
`zig build test-vjpm` passed 67/67 CLI tests, covering manifest and package-add
callers. This does not close cancellation, fatal-error expansion, or the
aggregate P3-01 evidence gate.
