# C++ native global code generation

<!-- VJ-DOC-SCOPE: historical implementation record; reviewed 2026-12-06 -->

The 2026-10-02 record covered native global access in the C++ component
runtime. Current checked global identity and initializer discovery are owned by
[`checked_global_identity.hpp`](../../engine/cpp/include/vj/checked_global_identity.hpp)
and [`checked_execution_instances.hpp`](../../engine/cpp/include/vj/checked_execution_instances.hpp);
native baseline emission is in
[`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).
The maintained product-session regressions include
[`native_scalar_handoff_preserves_global_commits`](../../tests/doctest/engine/component_product_session_test.cpp#L17774).

The original metrics, AOT controls, runtime profile, source review and acceptance
commands cite `docs/plan/evidence/cpp-native-global-codegen-2026-10-02/`, which is
absent from this checkout. Those reported figures cannot be independently
verified here and do not qualify current behavior or performance.
