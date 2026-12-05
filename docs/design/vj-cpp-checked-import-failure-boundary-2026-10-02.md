# Checked import failure boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The generic IR builder rejects unresolved imported declaration ownership before emitting the program. The current failure path is exercised by [`ir_builder_test.cpp`](../../tests/doctest/ir/ir_builder_test.cpp), including declaration-specific diagnostics. Checked module identity and source ownership are maintained by [`module.cpp`](../../src/module/module.cpp) and [`package_compilation.cpp`](../../src/module/package_compilation.cpp).

The October 2026 note's legacy `responseCore` environment failure, three-pair Node sample, and remaining direct-CFG migration statement are dated and stale as current product status. Its linked acquisition files are unavailable; its metrics and suite counts do not establish current acceptance or performance.
