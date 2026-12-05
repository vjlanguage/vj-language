# Typed body product boundary

`CheckedTypedBody` is an immutable checked projection with indexed expression and statement topology. Its copied fields drive checked CFG lowering; AST pointers remain for provenance and authenticated identities. Owners: [`include/vj/checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp), [`include/vj/checked_body_fact.hpp`](../../include/vj/checked_body_fact.hpp), [`engine/cpp/include/vj/checked_body_materialization.hpp`](../../engine/cpp/include/vj/checked_body_materialization.hpp), and [`engine/cpp/include/vj/checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp).

The separate `TypedBodyGraph` described by the former proposal is not implemented. Whether to replace this migration representation with a source-independent executable graph remains an architecture decision; no performance or acceptance claim is made here.
