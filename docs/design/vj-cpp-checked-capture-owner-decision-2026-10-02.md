# Checked closure capture owner

<!-- VJ-DOC-SCOPE: current scoped record; reviewed 2026-12-06 -->

The full capture-owner replacement remains unimplemented. Current semantic
capture inference is in `src/semantic/type_checker.cpp`; lambda IR lowering
copies capture bindings into IR capture-name/type tables in
`src/ir/ir_builder.cpp`. This record does not establish that the duplicate
capture discovery/reconstruction owners have been removed.

Two identity prerequisites are present: symbols carry compilation-local
`declaring_scope` in `include/vj/symbol_table.hpp`, and checked lambdas retain
their `checked_scope` in `include/vj/ast.hpp`. Syntax cloning clears the lambda
scope. Focused coverage is in:

- `tests/doctest/semantic/test_symbol_table.cpp`
- `tests/doctest/semantic/lambda_semantic_test.cpp`
- `tests/doctest/ir/ir_builder_test.cpp`

These pointers are session-local provenance, not serialized declaration IDs
or a complete capture descriptor. Mutable-cell ownership, transitive
forwarding, aggregate alias behavior, async lifetime, and the ordinary
five-strategy workload remain outside this evidence. The earlier capture
acquisition files are unavailable; no performance claim is retained.
