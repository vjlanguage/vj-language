# VJ Runtime Superset: package initialization Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_init` package-tool boundary on 2026-08-31.

## Boundary

`pm_init` creates the default project manifest and writes `vj.json`. It is a
C++ package-tool API, not a VJ standard-library function, so this boundary has
no VM/native VJ fixture. The owning native package test is the evidence source.

## Result representation

The public API returns `VJPackageInitResult`:

- `value` is the arena-owned `VJPackage*` on success and is null on failure.
- `error` is `NONE`, `INVALID_ARGUMENT`, `ALLOCATION_FAILED`, or
  `SAVE_FAILED`.
- `message` is null on success and is a stable diagnostic on failure.

The result invariant is `value != nullptr` exactly when `error == NONE`.
Invalid manager input is rejected before dereferencing it. Package allocation
failure is classified separately from a failed `vj.json` write, and the exact
save diagnostic is propagated from `package_save_manifest` into both the
structured result and the manager's existing error observation API.

## Verification

`zig build test-package` passed 39/39 package tests. The fixtures cover
successful initialization and default manifest values, invalid manager input,
and an unwritable project root. Existing CLI init fixtures continue to exercise
the command boundary using the structured result.
