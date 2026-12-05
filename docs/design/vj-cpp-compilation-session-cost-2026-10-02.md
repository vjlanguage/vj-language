# C++ compilation session cost

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 report contains diagnostic phase timings and a proposal for immutable builtin ownership and direct checked-CFG production. The linked acquisitions are unavailable in this checkout. The timings are nested, instrumented observations and are not current startup costs or savings estimates.

Current module graph and compilation-session ownership are implemented in [`package_compilation.cpp`](../../src/module/package_compilation.cpp) and [`package_compilation.hpp`](../../src/module/module_internal.hpp). Checked source publication consumes the compilation graph in [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp); checked expression lowering is in [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp). The old proposal and implementation checklist are superseded; this page is retained only as historical diagnostics.
