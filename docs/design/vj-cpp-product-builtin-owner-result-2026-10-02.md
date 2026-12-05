# C++ product builtin ownership

<!-- VJ-DOC-SCOPE: historical source map; reviewed 2026-12-06 -->

Builtin host identity is assigned in [`semantic_analyzer.cpp`](../../src/semantic/semantic_analyzer.cpp) and validated against source ownership in [`type_checker.cpp`](../../src/semantic/type_checker.cpp). Focused private-builtin rejection and owning-module acceptance cases are in [`type_checker_test.cpp`](../../tests/doctest/semantic/type_checker_test.cpp). The report's diagnostic profile and five-policy result files are absent from the cited evidence paths, so its measurements and totals cannot be independently verified. The current source map and tests define the maintained behavior.
