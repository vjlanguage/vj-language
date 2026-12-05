# Component CPU attribution

The component runtime's optional `ComponentCostProfile` reports diagnostic
function, phase and native-operation accounting. Profiled runs are excluded from
performance scores. Function and phase measurements overlap; the report's
separate fields are not additive. Function-level VM accounting is bounded by
serialized job turns and is not a native stack profile or a complete instruction
census.

The source owner is `engine/cpp/include/vj/component_cost_profile.hpp`;
`tests/doctest/engine/component_cost_profile_test.cpp` covers deterministic
accounting behavior. Historical acquisition percentages and rankings in this
record depend on specific instrumented binaries and workloads and should not be
used as current uninstrumented CPU attribution.
