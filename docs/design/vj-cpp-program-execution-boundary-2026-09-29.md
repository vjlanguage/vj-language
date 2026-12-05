# C++ Program Execution Boundary

**Status:** Historical prototype record, 2026-09-29. Its descriptor, Rust/C ABI, and migration status do not describe the selected product route.

The current product uses checked components. Routing is mapped in [current architecture](vj-current-architecture-2026-11-09.md); implementation owners are [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp), [`ComponentProductSession`](../../engine/cpp/include/vj/component_product_session.hpp), and the [product runner](../../engine/cpp/src/cpp_product_runner.cpp). Product-session behavior is covered by the registered [component product session tests](../../tests/doctest/engine/component_product_session_test.cpp).

The detailed 2026-09 prototype acceptance inventory and acquisition claims are not current qualification evidence. Consult the current source and maintained tests for behavior.
