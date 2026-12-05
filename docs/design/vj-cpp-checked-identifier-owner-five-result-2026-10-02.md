# Checked identifier owner: five-strategy result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 report records five-strategy sampled acceptance after imported identifier ownership changes. The raw observations and binaries are unavailable in this checkout; its tables do not qualify current performance or product behavior.

Current imported declaration ownership is maintained by [`module.cpp`](../../src/module/module.cpp) and [`package_compilation.cpp`](../../src/module/package_compilation.cpp); the checked source/CFG path is in [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp) and [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp). See the [current architecture map](vj-current-architecture-2026-11-09.md) for active owners.
