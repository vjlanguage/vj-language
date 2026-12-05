# Aggregate borrow admission

The checked CFG owner is [`aggregate_borrow_admission.hpp`](../../engine/cpp/include/vj/aggregate_borrow_admission.hpp), called by [`checked_cfg_admission.hpp`](../../engine/cpp/include/vj/checked_cfg_admission.hpp). The focused probes are in [`aggregate_admission_boundary_test.cpp`](../../tests/doctest/engine/aggregate_admission_boundary_test.cpp), registered as `test-doctest-aggregate-admission-boundary` in [`doctest.zig`](../../build/tests/doctest.zig).

The current verifier admits mutable aggregate views only as same-block receivers before a barrier. Calls, stores, CFG edges, escapes, and unknown operations end that scope. Owned copies may outlive the view. This conservative boundary does not implement general Copy/Move/Place ownership or justify shared mutable backing storage. The historical qualification and its limits remain in the [result record](vj-cpp-borrow-admission-result-2026-10-02.md).
