# C++ capture alias removal: five-strategy result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 cold-source public-read cohort reported five C++ strategy comparisons after synthetic capture aliases were removed. The raw acquisition directory is unavailable in this checkout, and the measurements do not isolate a causal performance effect. Treat the original figures as historical evidence only.

Current function/capture declaration ownership is implemented in [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp) and [`checked_body_materialization.hpp`](../../engine/cpp/include/vj/checked_body_materialization.hpp). The current runtime owner map is in the [architecture map](vj-current-architecture-2026-11-09.md).
