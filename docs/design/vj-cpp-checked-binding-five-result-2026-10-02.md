# C++ checked binding: five-strategy result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 five-strategy cold-source cohort reported checked binding changes while generic IR conversion remained. Its evidence prefix is not available in this checkout; the reported tables do not establish current performance or complete CFG migration.

Current semantic bindings are published by `type_checker.cpp` and consumed by [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp) for declaration, local, member, and storage ownership. Focused checked-graph and semantic binding fixtures remain in `tests/ir/test_cpp_checked_type_graph.cpp` and `tests/unit/test_cpp20_semantic.cpp`. Treat the old cohort as dated evidence only.
