# VJ Runtime Superset: package add Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the `pm_add` package-tool boundary on 2026-08-31.

## Boundary

`pm_add` loads the project manifest when needed, creates a dependency, saves
`vj.json`, and installs the dependency. It is a C++ package-tool API, not a VJ
standard-library function, so this boundary has no VM/native VJ fixture. The
owning native package and CLI tests are the evidence sources.

## Result representation

The public API returns `VJPackageAddResult`:

- `value` is true only when the dependency was added, saved, and installed.
- `error` classifies invalid input, manifest loading, dependency-name and
  constraint allocation/parsing, dependency-list allocation, manifest saving,
  and installation failure.
- `message` carries the exact diagnostic and is null on success.

The result invariant is `value == (error == VJPackageAddError::NONE)`. The
dependency-list owner now reports allocation failure instead of writing through
a null array. The CLI consumes the structured result directly. The install
result is propagated as an `INSTALL_FAILED` add result because installation is
its own public boundary.

## Verification

`zig build test-vjpm` passed 57/57 CLI tests, including successful runtime and
dev dependency additions and invalid-argument handling. `zig build test-package`
passed 39/39 package tests, including runtime/dev dependency insertion and
lockfile graph behavior. This does not close cancellation, fatal-error
expansion, or the aggregate P3-01 evidence gate.
