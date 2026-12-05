# C++ route index results (2026-10-03)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical product comparison. Its cited evidence archive
> is unavailable in this checkout. Reported values are not independently
> reproduced current-source qualification.

The October report attributed public-read throughput gains of 16–29%, CPU per
response reductions of 11–19%, and p95 reductions of 13–21% to a source
revision that included route-index, compiler-host, and module-admission changes.
It reported little write-throughput change and no consistent startup improvement.
The measurement therefore did not isolate route-index cost. The report also
stated that the runs were cold-source with warmable OS pages, not physical
cold-disk measurements, and that broader applications and platforms remained
unqualified. Preserve these numbers as reported historical results only.

## Current implementation owner

The product host executor builds and uses the immutable `HttpRouteIndex` in
[`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp).
The index and its value handling are declared in
[`http_route_index.hpp`](../../engine/cpp/include/vj/http_route_index.hpp) and
[`http_route_index_values.hpp`](../../engine/cpp/include/vj/http_route_index_values.hpp).
Focused source fixtures are present in
[`http_route_index_test.cpp`](../../tests/doctest/engine/http_route_index_test.cpp)
and [`http_route_index_values_test.cpp`](../../tests/doctest/engine/http_route_index_values_test.cpp). Their targets are registered as `test-doctest-http-route-index` and `test-doctest-http-route-index-values` in [`build/tests/doctest.zig`](../../build/tests/doctest.zig).

The comparison's raw archive at
`docs/plan/evidence/cpp-route-index-owner-2026-10-03/` is unavailable. Current
routing behavior is source-owned; the October benchmark is not current
performance acceptance.
