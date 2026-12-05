# C++ startup and request boundary (2026-10-02)

Historical diagnostic record. The original startup and request acquisition is
not present in this checkout. Its process counts, strategy ratios, profiler
intervals, and timing tables are not independently verifiable here and are not
current performance qualification.

The current ordinary C++ source path performs package dependency admission in
[`main.cpp`](../../src/main.cpp), then runs the checked source program through
[`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp) and
[`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp).
These owners establish the current routing boundary; they do not establish
startup latency or request performance.

The previous report's proposed single-session graph/lowering boundary is a
design direction, not an implemented guarantee. Recheck the current checked
graph and package resolver before using its duplicate-resolution analysis.
