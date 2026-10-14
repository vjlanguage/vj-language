# VJ Runtime Superset: package remove Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_remove` package-tool boundary on 2026-08-31.

## Boundary

`pm_remove` loads the project manifest when needed, removes a runtime or dev
dependency, and saves `vj.json`. It is a C++ package-tool API, not a VJ
standard-library function, so this boundary has no VM/native VJ fixture. The
owning native package and CLI tests are the evidence sources.

## Result representation

The public API returns `VJPackageRemoveResult`:

- `value` is true only when the dependency was found, removed, and saved.
- `error` classifies invalid input, manifest loading, a missing dependency,
  and manifest saving failure.
- `message` carries the exact diagnostic and is null on success.

The result invariant is `value == (error == VJPackageRemoveError::NONE)`. The
CLI consumes the structured result directly, with no nullable or boolean
compatibility path at the `pm_remove` boundary.

## Verification

`zig build test-vjpm` passed 58/58 CLI tests, including successful removal,
runtime/development dependency behavior, invalid manager input, and a missing
dependency negative case. This does not close cancellation, fatal-error
expansion, or the aggregate P3-01 evidence gate.
