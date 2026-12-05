# C++ checked literal ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Historical implementation and acceptance report for the October 2026 literal
> ownership change. Its test receipts and application acquisitions are not
> present in this checkout; its pass counts are not current verification.

Current checked string bytes are owned by
[`CheckedProgramLiterals`](../../engine/cpp/include/vj/checked_program_literals.hpp).
`BoundProgramLiterals` validates references and types, creates execution-owned
strings and roots, and derives runtime instruction arrays. The checked literal
table is serialized by
[`CheckedProgramTablesCodec`](../../engine/cpp/include/vj/checked_program_tables_codec.hpp)
and included in [`CheckedProgramArtifact`](../../engine/cpp/include/vj/checked_program_artifact.hpp).
The separate runtime [`ComponentLiteralPool`](../../engine/cpp/include/vj/component_literal_pool.hpp)
owns canonical program-string handles during execution.

The focused [literal binding fixture](../../tests/doctest/engine/checked_program_literals_test.cpp)
checks byte ownership, independent stores, GC roots, malformed references, and
candidate allocator cloning. It is registered by
[`build/tests/doctest.zig`](../../build/tests/doctest.zig). These source/test owners
do not establish the historical application timings or every product condition.

The old report claimed five strategy products and 180 source plus 45 storage-profile
gates passed, then linked a 30-cohort performance acquisition. Its local raw
evidence path, `docs/plan/evidence/cpp-literal-owner-replacement-2026-10-04/`, is
absent. The separate [result summary](vj-cpp-literal-owner-five-policy-results-2026-10-04.md)
records an attributed individual p95 failure; no current run or all-gates pass is
claimed here.
