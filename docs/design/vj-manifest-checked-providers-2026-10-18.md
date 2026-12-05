# Manifest-owned checked providers

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`src/module/package_manifest.cpp` parses the optional `checked.interface` and `checked.program` pair, enforces their artifact suffixes, and resolves both paths under the owning package root. `PackageCompilationSession::admit_checked_provider` authenticates the nearest manifest and loads that declared pair before importing the provider module. Provider composition and initialization graph validation are owned by `engine/cpp/src/cpp_product_compile.cpp`.

End-to-end fixtures are present in `engine/cpp/tests/manifest_provider_diamond_test.py` and `engine/cpp/tests/portable_dependency_callable_test.py`. This audit found no build or CI invocation of those scripts; the registered `tests/unit` oracles validate trace interpretation, not provider behavior. No execution or package-composition acceptance is claimed here.

This source map supersedes the preimplementation contract and repeated migration/acceptance lists. It does not establish the proposed independent-provider source/program/AOT matrix or performance qualification.
