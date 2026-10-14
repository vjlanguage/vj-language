# VJ Runtime Superset: lockfile entry add Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `lockfile_add_entry` package boundary on
2026-08-31.

## Boundary

`lockfile_add_entry` appends a copied lock entry to an arena-owned lockfile.
It is a C++ package API, not a VJ standard-library surface, so no VM/native VJ
fixture applies to this slice.

## Result representation

The public API returns `VJLockfileEntryAddResult`:

- `value` is true only after the expanded entry array has been allocated and
  the entry copied.
- `error` distinguishes invalid lockfile/entry/arena input from entry-list
  allocation failure.
- `message` is the exact failure description and is null on success.

Lockfile loading and installed-package lockfile collection consume the result
and stop on an append failure. The previous `void` boundary could continue
writing through a failed allocation and is no longer used.

## Verification

`zig build test-package` passed 43/43 tests, including successful entry append
and invalid lockfile/arena rejection. `zig build test-vjpm` passed 67/67 CLI
tests, including lockfile generation through install and update. This closes
only the lockfile-entry-add boundary; cancellation, fatal-error expansion, and
the aggregate P3-01 evidence gate remain open.
