# C++ HTTP Host Boundary

<!-- VJ-DOC-SCOPE: historical-record; reviewed 2026-12-05 -->

This file records a September 2026 sequence of C++ HTTP host and product
integration designs. Its checkpoint statuses and acceptance claims are
historical. The cited September JSON acquisitions are absent, so those claims
are not retained as verified gate results.

Current product ownership is described by the
[`architecture map`](vj-current-architecture-2026-11-09.md). The C++ runner
and HTTP transport are in
[`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp) and
[`http_transport.cpp`](../../engine/cpp/src/http_transport.cpp). Maintained
ordinary-run coverage includes captured async HTTP handlers and an HTTP handler
awaiting SQLite in [`cli.rs`](../../engine/rust/tests/cli.rs).
