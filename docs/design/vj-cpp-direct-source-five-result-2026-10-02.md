# C++ direct-source five-strategy result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 five-strategy VJBlog cohort reported direct checked-source CFG execution and cold-source public-read metrics. The build, benchmark, and source identity archives are unavailable in this checkout; the report’s ratios do not qualify current source or product performance.

Current checked source construction is implemented in
[`cpp_product_compile.cpp`](../../engine/cpp/src/cpp_product_compile.cpp) and
[`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp).
Direct checked CFG lowering is implemented in
[`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp).
