# Logical global storage ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->
> **Applicability:** Current checked storage and runtime ownership map. Dated source/package acquisition results are historical and do not establish broad application acceptance.

`CheckedGlobalId` combines a package identity with a package-local symbol. Each checked storage table carries a binding row per global slot, classified as `Definition` or `Import`. The storage linker selects one physical slot for each definition, maps imports to that slot, validates canonical type equivalence, and rewrites global load/store slots before publication. Missing or duplicate owners, incomplete rows, and type mismatches reject linking.

`CheckedPackageUnit` retains package-owned global definitions and their linked physical slots. `ComponentModuleState` allocates global domains for package definitions and routes linked slots to those domains; imported declarations do not allocate a second definition. Checked storage unit codecs and artifact codecs transport the binding metadata with versioned validation.

Current owners are `engine/cpp/include/vj/checked_global_identity.hpp`, `checked_program_tables_linker.hpp`, `checked_package_unit.hpp`, `component_module_state.hpp`, and `checked_storage_unit_codec.hpp`. Source construction maps checked declarations into package/global identities in `checked_source_construction.hpp`.

The maintained `logical_global_imports_share_one_storage_definition` regression in `tests/doctest/engine/component_product_session_test.cpp` covers two importer orders, shared mutation, one owner allocation, initializer behavior, ordinary/AOT artifact round trips, malformed bindings, missing/duplicate owners, and type mismatch. The suite is built as `test-component-product` in `build/runtime.zig`. This fixture uses explicit checked storage units; it does not by itself establish generic source-package identity stability, every nested/deferred placement, VJBlog acceptance, or performance.
