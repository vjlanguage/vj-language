# Checked Function Materialization Boundary

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Current checked component body and root-liveness ownership.
> The wider immutable checked-function catalogue remains a design proposal.

`CheckedComponentProgram::root_liveness` first ensures the function plan and a
complete executable body, then builds and caches `ComponentRootLiveness` for
that function. The published root map retains the exact body owner. Allocation
failure before publication leaves the cache retryable. This is root-map
materialization; it does not establish that checked-function catalogue
publication or whole-program deferred CFG is implemented.

The retained design constraint is that deferred executable materialization must
preserve complete checking and rejection of invalid uncalled bodies before
program effects. Root metadata must be ready before an activation or collection
can rely on it.

Owners and focused fixtures:

- [Checked component program](../../engine/cpp/include/vj/checked_component_program.hpp)
- [Root-liveness implementation](../../engine/cpp/include/vj/component_root_liveness.hpp)
- [Root-liveness fixture](../../tests/doctest/engine/component_root_liveness_test.cpp)
- [Product-session root-map fixture](../../tests/doctest/engine/component_product_session_test.cpp)
- [Source entry and checked-program admission](../../src/main.cpp)
