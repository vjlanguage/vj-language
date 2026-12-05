# Checked callable body boundary

Semantic publication records named callable formals, flags, and a sealed statement root; checked lambda structures carry ordered formals and captures; call structures own published generic and receiver arguments. Typed-body sealing validates these facts, and CFG lowering consumes them. Owners: [`checked_body_fact.hpp`](../../include/vj/checked_body_fact.hpp), [`checked_call_instantiation.hpp`](../../include/vj/checked_call_instantiation.hpp), [`checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp), `src/semantic/type_checker.cpp`, and [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp).

Portable external generic body transport and specialization remain incomplete; source-owned metadata does not close that acceptance gate. See the current [portable-template status](../plan/metrics/DEVELOPMENT.md).
