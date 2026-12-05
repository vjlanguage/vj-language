# C++ checked-body materialization

The ordinary C++ source path semantically checks and seals the complete
transitive package graph before constructing the executable owner. It then
publishes authenticated lazy function declarations; checked executable CFG is
materialized through a source-owned provider when a body crosses an execution
boundary. These are separate phases: lazy CFG lowering does not mean lazy
semantic checking.

Current implementation owners are `engine/cpp/src/cpp_product_compile.cpp`,
`engine/cpp/include/vj/checked_source_program.hpp`, and
`engine/cpp/include/vj/checked_component_program.hpp`. Maintained tests cover
lazy candidate plans, deferred-body publication and recovery, allocation
failure retry, orphan rejection, and one-time initializer execution in
`tests/doctest/engine/component_product_session_test.cpp`.

The cited October 2026 startup profiles, function counts, and `cpp-ir-startup`
experiment depend on absent evidence files and performance products. Their
measurements and backend-selection proposal are removed. Current source and
tests establish deferred executable-body construction, not a cold-start
improvement, full AOT coverage, or pre-effect admission of every backend body.
Measure the current ordinary product with retained build/workload identities
before making those claims.
