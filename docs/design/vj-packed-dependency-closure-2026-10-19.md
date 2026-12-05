# Packed semantic dependency closure

Semantic pack version 21 persists ordered static module dependencies and their checked context generations. `SemanticBodyStore` retains the dependency rows, canonical module-path bindings, and the nearest authenticated manifest snapshot. The codec validates row shape, uniqueness, generation format, and the shared row budget in [`semantic_dependency_codec.hpp`](../../include/vj/semantic_dependency_codec.hpp) and [`module_semantic_pack.cpp`](../../src/module/module_semantic_pack.cpp).

[`CheckedCompilationGraph`](../../include/vj/checked_compilation_graph.hpp) follows those rows, authenticates each live owner and generation, and checks reconstructed external nominal declarations against the authenticated packed owner without hydrating its source analyzer. Checked source construction seals the same provider witness in [`checked_source_construction.hpp`](../../engine/cpp/include/vj/checked_source_construction.hpp).

Focused regression cases in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp) cover nominal-only dependencies, missing or conflicting owners, generation and mapping rejection, bounded cycles, malformed wire rows, and external nominal normalization. They are selectable through `test-component-product-module` in [`runtime.zig`](../../build/runtime.zig). These component cases do not establish full ordinary-product or application acceptance.

The October 2026 provider-composition, source-shadow, and signature observations were not reproduced against current products in this audit; their acquisition records are unavailable. Treat them as historical leads, not current failures or resolved gates.
