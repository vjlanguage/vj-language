# HTTP transport drain

`HttpTransport::drain` stops new admission and completes after admitted
responses and socket output retire. The transport tracks socket lifetimes
separately from request lifetimes and checks `pendingOutputBytes()` after
callbacks uncork.

`ComponentHttpJobCoordinator::begin_drain` connects transport completion to the
host loop. Standalone shutdown registers SIGINT and SIGTERM through
`ProcessShutdown`; embedders must opt in. The transport tests cover repeated
drain, rejected re-listen, slow readers, bodyless responses, and signal-triggered
drain. The product-session tests exercise graceful SIGTERM shutdown.

Owners: `engine/cpp/src/http_transport.cpp`,
`engine/cpp/include/vj/component_http_job_coordinator.hpp`,
`engine/cpp/include/vj/process_shutdown.hpp`,
`tests/doctest/engine/http_transport_test.cpp`, and
`tests/doctest/engine/component_product_session_test.cpp`.
