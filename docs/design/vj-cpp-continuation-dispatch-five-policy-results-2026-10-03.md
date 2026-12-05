# Continuation Dispatch Result Record

This dated report originally described five-policy ARM64 measurements for continuation dispatch. Its cited raw archive is absent from this checkout, so the performance tables and acquisition totals are unverified and removed.

Current source has an ARM64 baseline block-index relative table after a bounds check. Phi predecessor selection remains a comparison chain. The x86-64 baseline uses comparison dispatch. See the [current dispatch owner boundary](vj-cpp-continuation-dispatch-decision-2026-10-03.md), [ARM64 emitter](../../engine/cpp/src/component_baseline_code.cpp), and [x86-64 emitter](../../engine/cpp/src/component_baseline_x86.cpp).

The surviving implementation does not establish a general five-policy dispatch design or a runtime performance result. The prior numerical claims should not be used as current qualification.
