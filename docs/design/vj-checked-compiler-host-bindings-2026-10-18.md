# Checked compiler host bindings

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`include/vj/compiler_host_contract.hpp` owns compiler host identities, signatures, effects and publication classes. `CompilerHostDeclarationPublisher` publishes the canonical symbols into `SemanticDeclarationCatalogue`; `CheckedPackageReferenceScope` admits and resolves those exact bindings for checked body materialization. Wire rows can reference a published host but cannot publish or retarget one.

The focused regression `canonical_package_references_use_checked_declarations` in `tests/doctest/engine/component_product_session_test.cpp` checks exact host membership and rejects forged identity, name, signature, effects, ownership and copied-symbol cases. It is included in the maintained `test-component-product` target in `build/runtime.zig`.

This source and fixture map does not establish the proposal's full portable-provider/source/program/AOT matrix or performance qualification. Its implementation chronology and duplicated invariant/acceptance lists are superseded by the current owners above.
