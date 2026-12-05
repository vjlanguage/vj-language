# C++ function body checking owner

Current semantic checking publishes per-body summaries and facts through the C++ `TypeChecker`; sealing copies checked structure into `CheckedTypedBody`. The body checker remains responsible for expression typing, bindings, captures, conversions, and body-local validation. Owners: [`semantic_analyzer.hpp`](../../include/vj/semantic_analyzer.hpp), [`checked_body_fact.hpp`](../../include/vj/checked_body_fact.hpp), [`checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp), and [`type_checker.cpp`](../../src/semantic/type_checker.cpp).

The 2026-10-02 proposal and old/new public-read measurements are historical. Their evidence bundle is absent, and its source/resource provenance was qualified. No current startup or memory result is claimed here; semantic correctness, runtime behavior, and performance remain separate acceptance scopes.
