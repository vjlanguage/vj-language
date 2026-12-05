# Blog asynchronous database owner proposal

This October 2026 document is a pre-replacement design contract for the Node Blog reference application. The corresponding Node application source is not present in this checkout, so its database lease, cancellation, transaction, and shutdown rules are not claims about shipped behavior.

The VJ C++ SQLite pool is a separate owner in `engine/cpp/include/vj/sqlite_pool.hpp`, with focused fixtures in `tests/doctest/engine/sqlite_worker_queue_test.cpp` and `tests/doctest/engine/database_resource_test.cpp`. These tests do not establish the proposed Node application behavior or cross-runtime acceptance.
