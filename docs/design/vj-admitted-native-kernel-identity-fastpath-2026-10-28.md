# Admitted Kernel Identity Fast Path (2026-10-28)

Historical rationale for the admitted aggregate-kernel path. The current
capability is `ComponentAdmittedExecutionKey` in
`engine/cpp/include/vj/component_value_access.hpp`; checked activation ownership
is enforced in `component_job_frames.hpp` and `component_job_operations.hpp`.
The cross-lane aggregate fixture is
`rooted_native_kernels_share_checked_publication` in
`tests/doctest/engine/component_product_session_test.cpp`. The dated benchmark
and build results are not current qualification.
