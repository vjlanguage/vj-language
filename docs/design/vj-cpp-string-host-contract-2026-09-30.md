# C++ String Host Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

`std.string` publishes the source intrinsics in [`intrinsic_module_provider.hpp`](../../src/module/intrinsic_module_provider.hpp). Their identities, arities, parameter categories, result categories, and publication modes are declared in [`compiler_host_contract.hpp`](../../include/vj/compiler_host_contract.hpp). `ComponentStringContract` lists the operations implemented by the C++ component runtime, and [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp) dispatches planned string operations to `ComponentString::execute`.

`ComponentString` validates the host identity, arity, scalar operands, canonical result shape, and heap authority before evaluating an operation. String operands are resolved through heap-issued validated views. Split requires a checked array-of-String result shape. The `std.string` source wrappers are in [`string.vj`](../../engine/vj/cpp/std/string.vj).

String positions and search results use Unicode scalar indices. Slicing rejects negative, reversed, and out-of-range bounds. Search returns `-1` when absent and treats an empty needle as a match at index zero. Replacement uses nonoverlapping matches; an empty needle inserts at each scalar boundary. Splitting on an empty separator returns one item per scalar, with empty input producing an empty array; a nonempty separator preserves empty parts. Trim uses Unicode White_Space. Case conversion uses locale-independent simple scalar mappings without normalization, full case folding, contextual mappings, or multi-scalar expansion. Unicode behavior is implemented by [`string_unicode.hpp`](../../engine/cpp/include/vj/string_unicode.hpp) and [`string_unicode.cpp`](../../engine/cpp/src/string_unicode.cpp).

Unicode trim and case conversion have focused checks in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp). The implementation rules above describe the C++ component boundary; they do not establish whole-product backend parity, application performance, or behavior outside the covered inputs.
