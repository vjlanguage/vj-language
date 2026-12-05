# C++ Semantic Call Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
> **Applicability:** Current owner map for checked identifier calls; the October direct-CFG and startup investigation is historical.

Semantic checking publishes `ASTCallExpr::checked_target` and
`checked_signature` after successful validation. The declaration identity is
borrowed from the semantic session; the signature alone is not a dispatch
target. The selected product path calls `vj_cpp_product_compile`, admits the
sealed checked graph, and lowers source directly to checked CFG through
`CheckedSourceProgram`. `CheckedExpressionCfg` consumes checked call targets.
The retained `IRBuilder` is a separate legacy path. This record establishes
current ownership, not a startup gain.

Owners: [`ASTCallExpr`](../../include/vj/ast.hpp),
[`type_checker.cpp`](../../src/semantic/type_checker.cpp),
[`cpp_product_compile.cpp`](../../engine/cpp/src/cpp_product_compile.cpp),
[`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp),
[`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp),
and the registered
[`lambda semantic suite`](../../tests/doctest/semantic/lambda_semantic_test.cpp).
Focused cases cover overload candidate probing, generic and dependent
arguments, callback context, ambiguous selection, and checked-call signature
publication/invalidation. They do not establish complete contextual overload
semantics across every call form.

The October acquisition paths cited by the former startup and overload
chronology are absent from this checkout. Its timings, intermediate failures,
rejected experiments, and acceptance receipts are not independently verifiable
here and are not current product evidence. A separate dated strategy report is
available at [`vj-cpp-semantic-ownership-five-result-2026-10-02.md`](vj-cpp-semantic-ownership-five-result-2026-10-02.md);
its cited raw acquisition is unavailable, so its reported measurements remain
unverified historical data.
