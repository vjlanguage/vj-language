# VJ Runtime `Option` / `Result` package manifest boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** package manifest loading only

## Contract

`package_load_manifest` returns `VJPackageLoadResult` rather than a nullable
`VJPackage*`. A successful load has `error == VJPackageLoadError::NONE` and a
non-null `value`; every failure has a null `value`, a stable error
classification, and a non-empty message. The package and its parsed strings
remain owned by the supplied arena. Failure messages use static storage.

The loader classifies invalid arguments, missing files, other open failures,
empty files, truncated or malformed manifests, and allocation failures
separately. It rejects an unclosed top-level object, invalid typed fields,
invalid dependency/script objects, invalid semantic versions, trailing input,
and manifests without a non-empty name. Field order does not affect the
parsed version.

All package-manager callers consume the explicit `value` field. No nullable
legacy manifest-loader entry point or implicit conversion remains.

## Evidence

`tests/package/test_package.cpp` covers:

- a real temporary manifest with version before name, returning `NONE` and the
  parsed package value;
- a missing file returning `NOT_FOUND`;
- a truncated object returning `INVALID_MANIFEST`; and
- a null arena returning `INVALID_ARGUMENT`.

The package manager test executable is the owning native tool boundary. The
manifest loader is not exposed as a VJ stdlib function, so a VJ VM/native
fixture is not applicable to this C++ package-tool slice. VJ-facing package
import and application startup remain separate runtime/package evidence gates.

Observed on 2026-08-31:

- `zig build test-package` passed 36/36 package/lockfile tests and 53/53
  package-manager CLI tests.
- `zig build` passed after the API migration.
- `git diff --check` passed.

This closes only the package manifest-load matrix cell. Package save/lockfile,
registry, manager operation error classification, cancellation/fatal-error
expansion, and the aggregate P3-01 evidence gate remain open.
