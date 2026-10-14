# VJ Runtime Superset: lockfile create Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `lockfile_create` package boundary on 2026-08-31.

## Boundary

`lockfile_create` constructs an arena-owned lockfile with the canonical lockfile
version. It is a C++ package API, not a VJ standard-library surface, so no
VM/native VJ fixture applies to this slice.

## Result representation

The public API returns `VJLockfileCreateResult`:

- `value` is non-null only after the lockfile object has been allocated and
  initialized.
- `error` distinguishes an invalid arena from lockfile allocation failure.
- `message` is the exact failure description and is null on success.

`lockfile_load`, install, and update consume the structured result and preserve
their owning failure classifications. No caller interprets a nullable lockfile
pointer as an unclassified construction status.

## Verification

`zig build test-package` passed 41/41 tests, including normal construction and
invalid-arena rejection. `zig build test-vjpm` passed 67/67 CLI tests,
including lockfile creation through install and update flows. This closes only
the lockfile-create boundary; lockfile entry mutation, cancellation, fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.
