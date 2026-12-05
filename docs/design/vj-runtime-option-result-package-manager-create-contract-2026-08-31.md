# VJ Runtime Superset: package manager create Result contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

Status: implemented for the `pm_create` package-tool boundary on 2026-08-31.

## Boundary

`pm_create` allocates and initializes the package manager, registry list, and
installed-package cache used by the shipped `vjpm` CLI and package tests. It is
a C++ package-tool API, not a VJ standard-library function, so no VM/native VJ
fixture applies.

## Result representation

The public API returns `VJPackageManagerCreateResult`:

- `value` is the initialized manager on success.
- `error` distinguishes invalid arena input, manager allocation failure,
  registry configuration failure, and installed-cache allocation failure.
- `message` carries the exact diagnostic and is null on success.

All callers consume `result.value` explicitly. A nullable manager pointer is no
longer used as both the success transport and the failure classification.

## Verification

`zig build test-vjpm` passed 67/67 CLI tests and `zig build test-package`
passed 39/39 package tests, including configured/default creation, the
invalid-arena negative case, staged/file-registry installation, and failure
propagation. This does not close cancellation, fatal-error expansion, or the
aggregate P3-01 evidence gate.
