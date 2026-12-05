# C++ native parameter transfer (2026-10-02)

The October five-strategy performance acquisition is absent from this checkout;
its response totals, allocation deltas, and comparative results are not
independently verifiable here and are not current qualification.

The current checked component call plan records source/destination slots,
generation-bound shapes and offsets, and reference leaves. It admits borrowed
parameter slots only under a synchronous read-only proof; runtime ownership,
initialization, and reference checks remain active. See
[`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp)
and the `native_borrowed_reference_parameter_survives_call` and
`borrowed_parameter_candidate_rejects_local_mutation` cases in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

These cases cover call-plan admission and selected runtime behavior. They do not
reproduce the historical five-strategy workload or its performance figures.
