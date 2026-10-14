# VJ Runtime `Option` / `Result` package lockfile save boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** package lockfile saving only

## Contract

`lockfile_save` returns `VJLockfileSaveResult` instead of a boolean sentinel.
`VJLockfileSaveError::NONE` is the successful unit result; failures carry a
stable non-empty message and are classified as `INVALID_ARGUMENT`,
`OPEN_FAILED`, or `WRITE_FAILED`.

The save path checks the lockfile/path arguments, file open, stream error, and
close result. Package-manager install and update propagate a save failure to
their existing structured error channel. No false-return alias or implicit
conversion remains.

## Evidence

`tests/package/test_package.cpp` covers the real dependency-graph save/load
round-trip and the lockfile load negative cases. The existing package-manager
install/update paths exercise lockfile writes through the new Result state.

The package manager test executable is the owning native tool boundary. The
lockfile API is not exposed as a VJ stdlib function, so a VJ VM/native fixture
is not applicable to this C++ package-tool slice. VJ-facing package import and
application startup remain separate runtime/package evidence gates.

Observed on 2026-08-31:

- `zig build test-package` passed 39/39 package/lockfile tests and 54/54
  package-manager CLI tests.
- `zig build` passed after the API migration.
- `git diff --check` passed.

This closes only the package lockfile-save matrix cell. Registry and manager
operation error classification, cancellation/fatal-error expansion, and the
aggregate P3-01 evidence gate remain open.
