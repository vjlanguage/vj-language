# C++ native catalog owner

The October continuation-object and direct-emission investigations describe retired implementations. Their linked acquisition directories are absent from this checkout, so the dated timings and comparative claims are historical report claims, not independently verified evidence.

Current source execution compiles a checked component program into an immutable `ComponentBaselineCode` catalog. An authenticated AOT package can load its `ComponentNativeImage`; ordinary AOT source execution builds the catalog before creating HTTP worker sessions. `ComponentExecutionTiers` publishes the catalog as both the baseline and optimized owner for the AOT package, preserving one checked-program identity and code lifetime.

Owners:

- [`ComponentBaselineCode`](../../engine/cpp/include/vj/component_baseline_code.hpp) and its implementation in [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp) compile and load catalogs.
- [`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp) chooses authenticated image loading or source compilation for multi-worker AOT startup.
- [`ComponentExecutionTiers`](../../engine/cpp/include/vj/component_execution_tiers.hpp) retains and publishes the immutable catalog.
- [`CheckedProgramArtifact`](../../engine/cpp/include/vj/checked_program_artifact.hpp) encodes and decodes native images.

Maintained coverage includes AOT tier ownership and promotion in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp), plus preparation-profile schema and thread ownership in [`aot_preparation_profile_test.cpp`](../../tests/doctest/engine/aot_preparation_profile_test.cpp). These component tests do not establish current cross-platform parity or workload performance.
