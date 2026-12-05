# SQLite Compiled Statement Ownership

This dated report originally combined five-policy workload measurements, correctness totals, and SQLite cache behavior. The cited acquisition directories are absent, so the historical numerical results and acceptance totals are removed.

`CompiledStatements` in [sqlite_connection.cpp](../../engine/cpp/src/sqlite_connection.cpp) retains exact-text statements on each connection, resets and clears bindings on release, tracks retained charge, promotes hits in its LRU, and retires statements that exceed its bounds or fail reset. The native owner tests cover count/byte budgets, reset and binding isolation, eviction, oversized statements, and recovery; the suite is registered in [build/tests/doctest.zig](../../build/tests/doctest.zig).

The implementation boundary remains source-backed. This note makes no performance claim and does not treat the missing 2026 measurements as current product qualification.
