# SQLite statement ownership (2026-10-03)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Dated implementation and benchmark record. The cited
> acquisition directory is unavailable in this checkout; reported ratios are
> not independently reproduced current-source qualification.

## Current owner

[`sqlite_connection.cpp`](../../engine/cpp/src/sqlite_connection.cpp) owns the
connection-local compiled-statement cache and optional cost observer. Only
exact SQL text admitted through the connection can be reused. Leases serialize
through the connection mutex; returned statements are reset and bindings
cleared before retention. The cache is bounded to 64 entries and 2 MiB, and
RAII owns finalization for statements not retained.

The registered focused fixture is
[`sqlite_statement_owner_test.cpp`](../../tests/doctest/engine/sqlite_statement_owner_test.cpp),
built by [`build/tests/doctest.zig`](../../build/tests/doctest.zig). It covers
reuse and eviction, schema changes, parameter binding and recovery, malformed
or oversized statements, row lifetime, and control-statement boundaries. This
page does not claim the fixture was run in this audit.

## Historical measurement

The October report described a 20-pair native comparison on one fixed
nineteen-route workload. It reported 22.1% lower CPU per response, 17.2% higher
throughput, and 16.3% lower p95. Startup and end-RSS intervals included one;
end RSS was not peak memory. The report attributed the source delta to the SQL
owner/profiler files and connection test, but its detailed acquisition is
missing at `docs/plan/evidence/cpp-sqlite-cost-owner-2026-10-03/`. Treat the
ratios as attributed historical results, not current performance acceptance.

The earlier connection-cost profiler separated prepare, bind, step, decode,
finalize, and parent intervals. Parent and child intervals overlap; instrumented
runs were diagnostic only. The historical profile is not a current cost model.
