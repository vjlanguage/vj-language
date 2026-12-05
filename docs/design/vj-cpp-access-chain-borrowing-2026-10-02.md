# C++ aggregate access-chain borrowing

Checked CFG lowering carries borrowed aggregate receivers through member access
and array indexing when the chain starts at an identifier and each index is an
integer literal or identifier. Sealed expression metadata records this
eligibility. CFG admission confines each borrow to receiver use in the same
block and epoch; returning, storing, branching, or passing it to a call is
rejected. See [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp)
and [`aggregate_borrow_admission.hpp`](../../engine/cpp/include/vj/aggregate_borrow_admission.hpp).

[`aggregate_admission_boundary_test.cpp`](../../tests/doctest/engine/aggregate_admission_boundary_test.cpp)
covers accepted receiver reads, escapes, cross-block use and owned-copy
acceptance. The old five-strategy acquisition is absent; its performance and
allocation figures are not current qualification.
