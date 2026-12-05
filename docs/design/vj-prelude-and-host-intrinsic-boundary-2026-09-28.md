# Prelude and Host Intrinsic Boundary

<!-- VJ-DOC-SCOPE: current C++ product owner map; source-reviewed 2026-12-05 -->

Date: 2026-09-28

## Current product boundary

The product prelude publishes the typed core `assert` capability and builtin types; the maintained prelude test checks its signature and the absence of 39 retired callable names (`tests/doctest/engine/component_prelude_test.cpp`). Compiler-private host functions are not source-visible prelude declarations. `VJCompilerHostPublication` distinguishes `CompilerPrivate`, `SourceIntrinsic`, and `CorePrelude` contracts in `include/vj/compiler_host_contract.hpp`.

User-facing standard-library APIs are VJ modules under `engine/stdlib/std/`. Runtime bindings are declared in `src/module/intrinsic_module_provider.hpp` and their compiler-owned argument/result identities are in `include/vj/compiler_host_contract.hpp`. An intrinsic wrapper is admitted only when its parsed declarations match the registered exports and each wrapper is a restricted direct call to its registered host function (`src/module/module.cpp`). Direct standard-library host wrappers are separately restricted to the configured standard-library root and registered source-intrinsic owner.

The product implementation uses parsed wrapper modules whose authenticated declarations are published as compiler-owned host bindings. The enforced product boundary in this page is the compiler-host identity table and authenticated wrapper publication described above. `VJCompilerHostContract` carries argument/result types and publication class; it does not declare an ABI-version field or general effect/failure schema.

## Verification owners

- Prelude declarations: `include/vj/compiler_host_contract.hpp`, `src/semantic/` builtin registration, and `tests/doctest/engine/component_prelude_test.cpp`.
- Intrinsic module registry and wrapper sources: `src/module/intrinsic_module_provider.hpp`.
- Wrapper authentication and direct standard-library publication: `src/module/module.cpp`, functions `module_loader_publish_intrinsic_owner` and `module_loader_publish_direct_stdlib_owner`.
- Checked host identities and typed argument/result descriptors: `include/vj/compiler_host_identity.hpp` and `include/vj/compiler_host_contract.hpp`.
- Maintained loader coverage: `tests/module/test_module.cpp`, test `module_loader_loads_intrinsic_modules_through_the_checked_source_pipeline`.

This page is an owner map; implementation and maintained tests define executable behavior.
