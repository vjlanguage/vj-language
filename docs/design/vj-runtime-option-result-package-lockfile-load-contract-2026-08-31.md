# VJ Runtime `Option` / `Result` package lockfile load boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** package lockfile loading only

## Contract

`lockfile_load` returns `VJLockfileLoadResult` instead of a nullable
`VJLockFile*`. A successful load has `VJLockfileLoadError::NONE` and a
non-null `value`; failures have a null `value`, a stable classification, and a
non-empty message. The lockfile and parsed values are owned by the supplied
arena.

The loader distinguishes invalid arguments, missing files, other open
failures, invalid lockfile fields, and lockfile allocation failure. Package
names, semantic versions, sources, integrity values, and dependency lists are
validated before the result is returned. Callers inspect the explicit `value`
field; no nullable lockfile-loader alias or implicit conversion remains.

## Evidence

`tests/package/test_package.cpp` covers:

- loading a real dependency graph saved to a temporary lockfile;
- missing lockfile classification;
- invalid semantic-version rejection; and
- invalid-argument rejection.

The package manager test executable is the owning native tool boundary. The
lockfile API is not exposed as a VJ stdlib function, so a VJ VM/native fixture
is not applicable to this C++ package-tool slice. VJ-facing package import and
application startup remain separate runtime/package evidence gates.

Observed on 2026-08-31:

- `zig build test-package` passed 39/39 package/lockfile tests and 54/54
  package-manager CLI tests.
- `zig build` passed after the API migration.
- `git diff --check` passed.

This closes only the package lockfile-load matrix cell. Lockfile save,
registry, manager operation error classification, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.
