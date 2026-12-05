# SQLite global allocation statistics policy

The SQLite amalgamation build includes [`sqlite_build_policy.h`](../../engine/cpp/include/vj/sqlite_build_policy.h), which sets `SQLITE_DEFAULT_MEMSTATUS=0` and rejects conflicting enabled builds. The ordinary runtime and focused test targets force-include this policy. [`sqlite_dependency_identity_test.cpp`](../../tests/doctest/engine/sqlite_dependency_identity_test.cpp) verifies the compiled option; statement-owner leak tests use a test allocator ledger rather than SQLite's disabled global counters.

This is a dependency/build policy, not evidence of a causal runtime gain. The 2026 allocation profiles and product acquisitions cited by the former report are absent from this checkout; no current comparative performance claim is made.
