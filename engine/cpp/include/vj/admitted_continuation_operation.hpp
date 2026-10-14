#pragma once

#include "vj/component_execution_types.hpp"
#include "vj/language_primitives.hpp"

namespace vj::engine::cpp {

// Private executable metadata, never serialized into checked artifacts. The
// executable allocation owns this immutable copy, not the frontend Function.
struct AdmittedContinuationOperation {
    Instruction instruction;
    std::uint32_t block;
    std::uint64_t index;
    AggregateLeaf aggregate_leaf = nullptr;
    std::vector<ScalarType> argument_types;
};

} // namespace vj::engine::cpp
