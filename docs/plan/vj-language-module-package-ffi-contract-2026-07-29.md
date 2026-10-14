# VJ module, package, and FFI contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-FOUNDATION-009`  
**Status:** Complete

## Module boundary

- A module is identified by its canonical normalized source path. `std.x`,
  `std/x`, and the equivalent resolved standard-library path share one module
  identity; relative imports resolve from the importing module's directory.
- Declarations are private by default. `export` is the public boundary;
  named imports, namespace imports, aliases, and explicit re-exports only see
  exported declarations. A private dependency declaration cannot leak through
  a wildcard or namespace re-export.
- Module loading is fail-closed. Self-imports, circular imports, conflicting
  re-export names, missing exports, and imported semantic/type failures produce
  an actionable loader or semantic diagnostic and do not leave an errored
  module reusable as a ready module.
- Initialization follows the loader's dependency graph and a module is not
  exposed as ready until parsing, export finalization, and semantic ownership
  are complete. No module may observe a partially finalized dependency.

## Package boundary

The supported package workflow is intentionally finite and reproducible:

- `vj.json` owns package name, package version, dependencies,
  devDependencies, and scripts.
- `vj.lock` owns the resolved package identity/version/source/dependency graph
  and integrity data. Frozen installation requires the lockfile and rejects
  manifest drift.
- A package identity is `(name, semantic version)`; dependency constraints are
  resolved before installation and transitive dependencies are recorded.
- The first supported source lane is project-local staged
  `vj_packages/<name>` or an explicit `VJPM_REGISTRY=file://...` source.
  Arbitrary host paths, authenticated remote registries, and implicit network
  access are not part of the product contract.
- `vjpm install`, `add`, `update`, frozen install, file-backed publish/install
  round-trip, lifecycle-script policy, and fail-closed missing/remote sources
  are tested from temporary clean project directories. This is the clean-host
  package proof available in the current foundation; it does not claim a
  public registry.

## Native and FFI boundary

- The installed public C ABI in `include/vj/*.h` is the boundary for native
  embedding. ABI-visible structs and versioned backend APIs must carry an
  explicit version or documented stable layout.
- FFI contexts own registered types and loaded libraries. A context destroy
  closes libraries it owns; a library close invalidates that library handle;
  bound functions and signatures have explicit free operations.
- Unsupported signatures and variadic signatures fail with an FFI error rather
  than being guessed or silently truncated. Marshalling performs explicit type
  checks and conversion only for the documented numeric widening cases.
- VM and native VJ entrypoints use the same source contract. A feature is
  target-limited only when the owning API says so; it is not silently replaced
  by a fake VJ implementation.

## Evidence

- `tests/misc/testModulePackageFfiBoundary.vj` is a two-file named-export
  module fixture and passes in VM and native executable modes.
- `tests/module/test_module.cpp` and
  `tests/module/test_module_edge_cases.cpp` cover visibility, canonical path,
  re-export, circular import, module state, and actionable cross-module
  diagnostics.
- `zig build test-module` passes 60/60 core module tests and 31/31 edge-case
  tests.
- `zig build test-package` passes 33/33 package/lockfile tests.
- `zig build test-vjpm` passes 53/53 CLI tests, including clean-project
  install, frozen lockfile, file-registry round-trip, transitive dependency,
  lifecycle, and fail-closed source behavior.
- `zig build test-ffi` passes 27/27 FFI tests, including context/library
  destruction, C calls, VM integration, marshalling, and unsupported ABI
  rejection.

## Non-goals

- No public remote registry or authentication flow is implied.
- No automatic package code execution beyond the documented install lifecycle
  policy.
- No ABI promise for internal headers or private runtime symbols.
