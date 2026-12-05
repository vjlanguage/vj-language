# Applied nominal type identity

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
> **Applicability:** Current C++ type relation behavior. This record does not qualify all source, provider, artifact, or cross-module paths.

For owned nominal structures, `type_equal_impl` compares ordered applied arguments and the declaration identity. Structure constraints require the same declaration and equal operands. The prior pre-implementation decision and its migration checklist are obsolete.

Owners: [`type.cpp`](../../src/semantic/type.cpp), which implements `type_equal_impl` and `terminal_constraint_satisfied`; current checked-type graph coverage is in [`checked_type_graph_test.cpp`](../../tests/doctest/engine/checked_type_graph_test.cpp). The original `Box<int>` versus `Box<string>` constraint counterexample is not present in this checkout, and the linked acquisition is absent. No focused regression for that exact counterexample is claimed here.
