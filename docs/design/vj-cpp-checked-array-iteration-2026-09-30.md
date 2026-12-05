# Checked array iteration in C++ execution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

Array `for-in` lowering is implemented in [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp). It copies the checked collection into a snapshot, captures its length, and emits indexed reads with CFG blocks for increment, continue, break, and exit. `.length` is a read-only integer property; assignment rejection is owned by semantic checking. This is the builtin array path, not a general iterator protocol.

The direct CFG regression in [`test_cpp_checked_type_graph.cpp`](../../tests/ir/test_cpp_checked_type_graph.cpp) exercises mutation isolation, break/continue, nested loops, empty arrays, early return, record elements, async calls, append during iteration, and expected results. Runtime for-in behavior also has registered cases in [`test_for_in_destructuring.cpp`](../../tests/doctest/runtime/test_for_in_destructuring.cpp). These focused tests do not establish all-five-strategy application or performance acceptance.
