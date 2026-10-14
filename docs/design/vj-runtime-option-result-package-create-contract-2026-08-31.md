# VJ Runtime Superset: package create Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `package_create` package boundary on 2026-08-31.

## Boundary

`package_create` constructs an arena-owned package and its heap-owned scripts
table. It is a C++ package API, not a VJ standard-library surface, so no
VM/native VJ fixture applies to this slice.

## Result representation

The public API returns `VJPackageCreateResult`:

- `value` is non-null only after the package object, copied name, and scripts
  table have all been created.
- `error` distinguishes invalid arguments from package-object, package-name,
  and scripts-table allocation failures.
- `message` is the exact failure description and is null on success.

The manifest parser maps invalid package data to `INVALID_MANIFEST` and maps
construction allocation failures to `OUT_OF_MEMORY`. `pm_init` consumes the
structured result and preserves its failure message; no nullable package
pointer remains as the construction status.

## Verification

`zig build test-package` passed 40/40 tests, including normal construction and
invalid arena/name/length rejection. `zig build test-vjpm` passed 67/67 CLI
tests, including manifest initialization and package-manager propagation.
This closes only the package-create boundary; cancellation, fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.
