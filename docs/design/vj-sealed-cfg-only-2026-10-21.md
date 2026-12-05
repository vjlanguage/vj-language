# Sealed typed-body CFG lowering

`CheckedExpressionCfgImpl::lower_function` accepts a `CheckedTypedBody` whose callable entry is published and owned by that body. Its private lowering path rejects missing or invalid sealed identities. The class exposes no direct AST-expression lowering entry.

Owner: `engine/cpp/include/vj/checked_expression_cfg.hpp`.

Related coverage: `tests/doctest/engine/component_product_session_test.cpp` exercises checked-body admission and source-free body images. These fixtures do not establish complete language coverage.
