# LLVM target registration record

This is a historical record of native/trace provider registration and its
operation ABI 2 acceptance. Those provider APIs and their acquisition products
are absent from the current component source tree, so the recorded load races,
workload counts, and performance results are not current product claims.

The maintained backend registry is in `src/codegen/backend.cpp`; LLVM target
initialization is in `src/codegen/llvm_backend.cpp`. Do not use the old
provider acceptance tables as current LLVM backend coverage.
