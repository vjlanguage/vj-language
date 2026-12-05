# C++ UTC date-time host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The `std.datetime` C++ host implements `formatUtc(int, string) -> string` and `parseUtc(string, string) -> int?`. Formatting uses UTC calendar conversion and rejects invalid timestamps or outputs over the configured size bound. Parsing consumes the full input, validates calendar/time fields, rejects embedded NUL and unsupported timezone/ordinal/week directives, and returns null for malformed input.

Implementation is in [`datetime_host.hpp`](../../engine/cpp/include/vj/datetime_host.hpp), dispatched through [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp). The maintained host regression is [`datetime_host_test.cpp`](../../tests/doctest/engine/datetime_host_test.cpp), with ordinary-source coverage in [`testTimeDeterministicPlatform.vj`](../../tests/misc/testTimeDeterministicPlatform.vj) and [`cppDatetimeSource.vj`](../../tests/fixtures/cppDatetimeSource.vj). The old B-only source cohort and unavailable evidence archives do not establish all-policy application parity or performance.
