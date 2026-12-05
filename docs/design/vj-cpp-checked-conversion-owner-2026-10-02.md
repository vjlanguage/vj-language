# C++ checked conversion evidence owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The semantic checker publishes arena-owned `ASTCheckedConversion` chains, including contextual conversions, flow narrowing, and assignment storage conversions. Direct checked CFG lowering consumes these records in source order and validates source/target types before emitting representation operations. Unsupported representations fail lowering rather than receiving implicit authorization.

Owners: [`type_checker.cpp`](../../src/semantic/type_checker.cpp) records accepted decisions; [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp) materializes contextual Any boxing, numeric conversion, optional wrapping/unwrapping, and storage conversion. The semantic evidence regression is in [`test_cpp20_semantic.cpp`](../../tests/unit/test_cpp20_semantic.cpp). Historical 2026 validation and benchmark archives linked below are unavailable and do not qualify current runtime parity or performance.
