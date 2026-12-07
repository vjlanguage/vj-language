# HTTP runtime ownership

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

The selected product uses the Zig-built C++ runtime. The public VJ service API
and route composition are in [`std.http`](../../engine/vj/cpp/std/http.vj) and
[`std.httpRouter`](../../engine/stdlib/std/httpRouter.vj) (unavailable). Native transport is
implemented by [`http_transport.cpp`](../../engine/cpp/src/http_transport.cpp);
the checked component callback coordinator is
[`component_http_job_coordinator.hpp`](../../engine/cpp/include/vj/component_http_job_coordinator.hpp).
VJBlog assembles its application routes in [`api.vj`](../../vjblog/api.vj).

Focused maintained coverage includes
[`http_transport_test.cpp`](../../tests/doctest/engine/http_transport_test.cpp),
the request, response, route-index and multipart modules under
[`tests/doctest/engine`](../../tests/doctest/engine), and the ordinary CLI
contract in [`test_http_transport_contract.sh`](../../tests/express/test_http_transport_contract.sh).

The former Rust/Tokio replacement sequence and its present-tense progress
statements describe an earlier implementation generation. They do not define
current ownership or establish complete HTTP protocol parity, VJBlog acceptance,
or performance qualification. Consult the
[current architecture map](vj-current-architecture-2026-11-09.md) for product
routing and qualify behavior only against the invoked test or workload.
