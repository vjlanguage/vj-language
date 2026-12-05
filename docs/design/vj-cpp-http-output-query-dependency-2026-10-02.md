# HTTP pending output query

The maintained uWebSockets patch adds `pendingOutputBytes()` to the response
type. `scripts/build/dependencies/uwebsockets-output-query.patch` is applied to
`src/vendor/uWebSockets/src/HttpResponse.h`.

`HttpTransport::drain` in `engine/cpp/src/http_transport.cpp` uses this query
after socket callbacks to decide when output has drained. The transport and
product-session drain behavior is covered by
`tests/doctest/engine/http_transport_test.cpp` and the HTTP shutdown cases in
`tests/doctest/engine/component_product_session_test.cpp`. Historical build
and platform qualification counts from the original change do not describe
current release coverage.
