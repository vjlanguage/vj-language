# HTTP Response State Across Async Continuation

<!-- VJ-DOC-SCOPE: historical-record; reviewed 2026-12-05 -->

This file records a September 2026 investigation of the retired VM HTTP
continuation path. Its `ResponseState` proposal, observed failures, and
implementation sequence do not describe the selected product runtime.

The current product route is the C++ `component-runtime` described in the
[`architecture map`](vj-current-architecture-2026-11-09.md). Current transport
response storage and wire validation are owned by
[`http_transport.cpp`](../../engine/cpp/src/http_transport.cpp) and
[`http_response_headers.hpp`](../../engine/cpp/include/vj/http_response_headers.hpp),
with coverage in [`http_response_headers_test.cpp`](../../tests/doctest/engine/http_response_headers_test.cpp).
