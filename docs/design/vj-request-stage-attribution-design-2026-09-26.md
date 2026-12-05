# HTTP request and database timing attribution

Status: current source map, rechecked 2026-12-05. This page records diagnostic
ownership only; it makes no performance or per-request CPU claim. The
September 2026 acquisition files cited by the former design are absent from
this checkout, so its request-rate and timing results are not retained.

[`HttpTransport::Impl::Profile`](../../engine/cpp/src/http_transport.cpp)
is allocated only when `VJ_HTTP_PROFILE` is enabled. It bounds the latency
histogram to 65,536 one-microsecond buckets, the optional trailing window to
65,536 requests, and sampled request records to 4,096. Request IDs are reduced
to a safe fingerprint. Records distinguish request span, database admission,
handler response, and response write wall times; they do not measure CPU
consumed by an individual request.

[`ComponentHostExecutor`](../../engine/cpp/include/vj/component_host_executor.hpp)
passes the diagnostic request identity to database operations. The request
ledger and service fixture in
[`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp)
verify per-request database timing fields. The client/server correlator is
covered by six tests in
[`test_http_request_span_correlation.py`](../../tests/unit/test_http_request_span_correlation.py).
These are diagnostic contracts, not workload acceptance or a runtime redesign
qualification.
