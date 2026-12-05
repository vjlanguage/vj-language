# Checked CFG feedback ownership

`checked_cfg_feedback.hpp` derives advisory successor feedback bits from a
checked body and its block topology. The component execution tier consumes that
feedback when recording synchronous loop backedges. The source owners are
`engine/cpp/include/vj/checked_cfg_feedback.hpp` and
`engine/cpp/include/vj/component_execution_tiers.hpp`.

`tests/doctest/engine/checked_cfg_feedback_test.cpp` covers the derived graph
facts. The old stack-sample claim and before/after workload qualification are
not linked to retained raw evidence in this checkout, so no CPU or memory
benefit is claimed here. This note describes the C++ checked-CFG feedback
boundary; emitted-native callback behavior remains separate.
