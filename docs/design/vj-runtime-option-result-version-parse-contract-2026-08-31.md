# VJ Runtime Superset: version parse Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `version_parse` package boundary on 2026-08-31.

## Boundary

`version_parse` parses a bounded semantic-version string. It is a C++ package
API, not a VJ standard-library function, so no VJ VM/native fixture applies to
this slice.

## Result representation

The public API returns `VJVersionParseResult`:

- `value` is the parsed version and is written transactionally in a local
  value, so invalid input cannot leave a partially written output object.
- `error` distinguishes invalid arguments from invalid version format.
- `message` carries the exact static diagnostic and is null on success.

The former output-pointer and boolean status contract is removed. Constraint,
manifest, and lockfile parsing consume the structured result directly.

## Verification

`zig build test-package` passed 44/44 tests, including supported version forms,
invalid arguments, malformed components, and trailing input. `zig build
test-vjpm` passed 67/67 CLI tests, covering manifest, lockfile, install, and
update callers. This does not close cancellation, fatal-error expansion, or
the aggregate P3-01 evidence gate.
