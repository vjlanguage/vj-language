# VJ Runtime Superset: lockfile entry lookup Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `lockfile_get_entry` package boundary on
2026-08-31.

## Boundary

`lockfile_get_entry` looks up a named entry in an arena-owned lockfile. It is a
C++ package API, not a VJ standard-library surface, so no VM/native VJ fixture
applies to this slice.

## Result representation

The public API returns `VJLockfileEntryLookupResult`:

- `value` is non-null only when a matching entry is present.
- `error` distinguishes invalid lockfile/name/length input from a valid lookup
  with no matching entry.
- `message` is the exact failure description and is null on success.

Lockfile collection, frozen validation, install, update, and tests consume the
structured result. Missing entries remain normal lookup misses where callers
need to install or report them; invalid query state propagates as an owning
operation failure.

## Verification

`zig build test-package` passed 43/43 tests, including hit, missing-entry,
null-lockfile, and zero-length-name cases. `zig build test-vjpm` passed 67/67
CLI tests, including frozen/install/update lockfile paths. This closes only the
lockfile-entry lookup boundary; cancellation, fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.
