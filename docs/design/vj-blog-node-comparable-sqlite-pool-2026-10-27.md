# Blog SQLite pool proposal

This October 2026 proposal does not establish a Node application implementation or cross-runtime qualification. The maintained `SqlitePool` is the C++ component runtime owner in `engine/cpp/include/vj/sqlite_pool.hpp`; focused C++ fixtures are in `tests/doctest/engine/sqlite_worker_queue_test.cpp` and `tests/doctest/engine/database_resource_test.cpp`.

The earlier seven-read/one-write versus two-shared-handle comparison is historical diagnostic context. It does not establish controlled performance or scheduling equivalence. No Node pool implementation or matching application test is present in this checkout.
