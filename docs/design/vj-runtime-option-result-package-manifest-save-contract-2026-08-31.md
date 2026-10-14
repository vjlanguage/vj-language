# VJ Runtime `Option` / `Result` package manifest save boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** package manifest saving only

## Contract

`package_save_manifest` returns `VJPackageSaveResult` instead of a boolean
sentinel. `VJPackageSaveError::NONE` is the successful unit result; failures
carry a stable non-empty message and are classified as `INVALID_ARGUMENT`,
`OPEN_FAILED`, or `WRITE_FAILED`.

The save path checks the package/path arguments, file open, stream error, and
close result. Callers inspect the explicit error state. No false-return alias
or implicit conversion remains.

## Evidence

`tests/package/test_package.cpp` covers:

- saving a real package to a temporary manifest and loading it back;
- null package/path argument rejection; and
- failure to open a manifest below a missing parent directory.

The package manager test executable is the owning native tool boundary. The
save API is not exposed as a VJ stdlib function, so a VJ VM/native fixture is
not applicable to this C++ package-tool slice. VJ-facing package import and
application startup remain separate runtime/package evidence gates.

Observed on 2026-08-31:

- `zig build test-package` passed 38/38 package/lockfile tests and 54/54
  package-manager CLI tests.
- `zig build` passed after the API migration.
- `git diff --check` passed.

This closes only the package manifest-save matrix cell. Lockfile, registry,
manager operation error classification, cancellation/fatal-error expansion,
and the aggregate P3-01 evidence gate remain open.
