# Checked callable body product

Semantic publication records named-function formals, flags and a sealed
statement root. Lambda structures carry ordered formals and captures; call
structures own checked generic and receiver arguments. `CheckedTypedBody::seal`
validates these records and indexed expression/statement topology, which
checked CFG lowering consumes. AST pointers remain for source provenance and
authenticated identities.

[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
covers successful sealing and malformed statement/expression index rejection.

Owners: [`checked_body_fact.hpp`](../../include/vj/checked_body_fact.hpp),
[`checked_call_instantiation.hpp`](../../include/vj/checked_call_instantiation.hpp),
[`checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp),
[`checked_body_materialization.hpp`](../../engine/cpp/include/vj/checked_body_materialization.hpp),
[`type_checker.cpp`](../../src/semantic/type_checker.cpp), and
[`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp).

Portable external generic body transport and specialization remain incomplete;
source-owned metadata does not close that acceptance gate. See the current
[portable-template status](../plan/metrics/DEVELOPMENT.md). A separate
source-independent `TypedBodyGraph` is not implemented; replacing the current
projection remains an architecture decision described in the [redesign record](vj-executable-body-ownership-redesign-2026-10-14.md),
with no performance claim made.
