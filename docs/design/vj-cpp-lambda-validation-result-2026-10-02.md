# Lambda body checking boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

`type_check_lambda` resets prior checked metadata, uses an inferred function
signature for contextual parameter/return types, and still checks the lambda
body. Block lambdas receive their own function context and non-void block
lambdas without a return are rejected. See `src/semantic/type_checker.cpp`.

Focused semantic probes cover invalid expression and block lambdas inside an
uncalled function, plus contextual parameter inference:
`tests/doctest/semantic/lambda_semantic_test.cpp`.

The old five-strategy benchmark and product-gate acquisitions cited by this
record are absent from the checkout. Its measurements and counts cannot be
reverified here and do not qualify the current product. The detailed historic
ratios remain in the [performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
