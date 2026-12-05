# C++ callable identity workload record

This is a historical five-strategy benchmark record from 2026-10-01. Its
workload and startup measurements belong to the recorded product generations.
The referenced result and attribution files are absent from this checkout, so
the numeric claims are not reproducible here and do not establish current
performance.

Current checked callable identity is represented by `CheckedFunctionId` and
bound to checked source functions in
[`checked_linked_program.hpp`](../../engine/cpp/include/vj/checked_linked_program.hpp),
[`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp),
and [`cpp_product_compile.cpp`](../../engine/cpp/src/cpp_product_compile.cpp).
