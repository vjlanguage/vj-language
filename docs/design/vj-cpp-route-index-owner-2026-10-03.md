# C++ HTTP route index

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

`HttpRouteIndex` owns immutable method/path matching metadata; handler values,
parameter decoding and middleware remain with the VJ runtime. The selected host
executor builds the index and dispatches through it in
[`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp).
The matcher preserves registration order for incomparable patterns and keeps
original route indices for the application handler table in
[`http_route_index.hpp`](../../engine/cpp/include/vj/http_route_index.hpp).

The differential matcher target is `zig build test-doctest-http-route-index`
([registration](../../build/tests/doctest.zig#L912)). Checked resource binding
is covered by `zig build test-doctest-http-route-index-values`
([registration](../../build/tests/doctest.zig#L3590)). These tests establish
component behavior, not application performance qualification.

The October 2026 benchmark archive is absent. See the [reported results](vj-cpp-route-index-results-2026-10-03.md); its measurements are historical and do not isolate the route-index change from the accompanying compiler and module changes.
