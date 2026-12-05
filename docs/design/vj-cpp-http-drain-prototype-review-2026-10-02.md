# HTTP drain prototype

This is a historical record of a rejected transport-drain prototype. Its
request-map-only completion rule was insufficient because socket output can
remain buffered after request completion.

The maintained owner tracks socket output through
`HttpTransport::drain` and `pendingOutputBytes()` in
`engine/cpp/src/http_transport.cpp`. Current behavior is covered by
`tests/doctest/engine/http_transport_test.cpp`.
