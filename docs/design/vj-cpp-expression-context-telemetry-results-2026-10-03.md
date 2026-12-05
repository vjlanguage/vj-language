# C++ expression context ownership and telemetry results

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 report combines semantic conversion regressions with a short, unscored five-strategy telemetry cohort. Its sealed acquisition and raw observations are unavailable in this checkout; the short diagnostic cannot establish sustained performance or causal attribution.

Current contextual and storage conversion decisions are published by [`type_checker.cpp`](../../src/semantic/type_checker.cpp) and consumed by [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp). Maintained semantic evidence lives in [`test_cpp20_semantic.cpp`](../../tests/unit/test_cpp20_semantic.cpp). The separately recorded old metrics are not current product scores; see the current source contract rather than this report for implementation behavior.
