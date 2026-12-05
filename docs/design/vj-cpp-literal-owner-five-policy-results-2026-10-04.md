# Literal-owner five-policy results

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Attributed October 2026 ARM64/macOS application results. The report's raw
> acquisition directory and strict replay payload are absent from this checkout;
> values below are not independently verifiable here and are not current scores.

The original report describes five C++ strategies, two SQLite profiles, three
workload phases, and ten alternating VJ/Node pairs per cohort. It reports 600
comparative processes and 26.2 million validated load responses. The report says
one persisted-write p95 pair exceeded its stated gate: Trace JIT, rollback/FULL,
round 10, 19.145792 ms versus 8.909750 ms (2.148858x). Other cohort medians do
not clear that individual failure. The report attributes the result to the fixed
application and 2026-10-04 product generation; it does not establish current
performance or causal effect of literal ownership.

The report cites
`docs/plan/evidence/cpp-literal-owner-replacement-2026-10-04/`, which is absent.
The independent replay digest printed in the original report cannot be checked
against a local replay file here. Preserve the failure and ratios only as
attributed historical values.

Current literal ownership is implemented by
[`CheckedProgramLiterals`](../../engine/cpp/include/vj/checked_program_literals.hpp)
and [`ComponentLiteralPool`](../../engine/cpp/include/vj/component_literal_pool.hpp).
[`CheckedProgramTablesCodec`](../../engine/cpp/include/vj/checked_program_tables_codec.hpp)
serializes and restores the literal table as part of the checked artifact path in
[`checked_program_artifact.hpp`](../../engine/cpp/include/vj/checked_program_artifact.hpp).
The focused [literal ownership test](../../tests/doctest/engine/checked_program_literals_test.cpp)
is registered in [`doctest.zig`](../../build/tests/doctest.zig); it checks pool identity,
UTF-8 bytes, separate value-store roots, invalid references and allocator ownership.
It provides correctness coverage, not a performance qualification.
