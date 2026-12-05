# HTTP pending output query

The maintained uWebSockets patch extends the response type in
`src/vendor/uWebSockets/src/HttpResponse.h`. The build applies
`scripts/build/dependencies/uwebsockets-output-query.patch` to the pinned
upstream header.

`HttpTransport::drain` in `engine/cpp/src/http_transport.cpp` uses
`pendingOutputBytes()` after socket callbacks to decide when output has
drained. The live transport uses `beginFixed()` and `beginChunked()` to emit
the whole header section at commitment. `flushPendingOutput()` lets a
writable callback drain bytes owned by uWebSockets before submitting more
chunks. The transport and
product-session drain behavior is covered by
`tests/doctest/engine/http_transport_test.cpp` and the HTTP shutdown cases in
`tests/doctest/engine/component_product_session_test.cpp`. Historical build
and platform qualification counts from the original change do not describe
current release coverage.
