# Checked module initialization graph

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`CheckedSourceProgram::admit_construction_catalog` derives module owners, ordered imports and initializer identities from sealed checked instances. `CheckedModuleInitializationGraph::admit` requires exact admitted module witnesses, unique owned initializer bodies, complete module/initializer coverage and an acyclic graph. `schedule(root)` returns initializer identities for the root's reachable modules in dependency postorder; stored import order determines sibling order. `cpp_product_compile.cpp` composes provider graphs, admits the combined graph, selects the root schedule, and passes that order to storage linking. `ComponentProductSession::ensure_initializers` executes the published initializer sequence once before driving the entry.

The graph is composed for checked providers in `engine/cpp/src/cpp_product_compile.cpp`, transported by `engine/cpp/include/vj/checked_module_initialization_codec.hpp`, and revalidated when storage units are linked. Focused graph and product coverage lives in `tests/doctest/engine/component_product_session_test.cpp`, which is compiled into the maintained `test-component-product` suite in `build/runtime.zig`. The graph case is selectable through the isolated product-module runner.

These owners and fixtures establish the graph contract, not complete source/provider/program/AOT service acceptance or performance qualification. The October proposal and its duplicated invariant and migration lists are superseded by these source owners.
