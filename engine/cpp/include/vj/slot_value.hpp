#ifndef VJ_CPP_SLOT_VALUE_HPP
#define VJ_CPP_SLOT_VALUE_HPP

#include "vj/component_execution_types.hpp"

namespace vj::engine::cpp {

inline constexpr std::uint64_t program_function_tag = std::uint64_t{2} << 62;
inline constexpr std::uint64_t function_identity_tag_mask = std::uint64_t{3} << 62;

[[nodiscard]] inline bool decode_program_function_identity(
    std::uint64_t payload, std::uint32_t& identity) noexcept {
    const auto tag = payload & function_identity_tag_mask;
    if (tag != 0 && tag != program_function_tag) return false;
    payload &= ~function_identity_tag_mask;
    if (payload > UINT32_MAX) return false;
    identity = static_cast<std::uint32_t>(payload);
    return true;
}

// Reconstruct public tagged values from checked machine slots. Nullable heap
// references use the invalid zero handle as their empty alternative.
[[nodiscard]] inline VjValue slot_value(ScalarType type, std::uint64_t payload,
    std::uint32_t value_arena, std::uint32_t task_arena) noexcept {
    switch (type) {
        case ScalarType::Void: return {VJ_VALUE_NULL, 0, payload};
        case ScalarType::NullableHandle:
            if (payload == 0) return {VJ_VALUE_NULL, 0, 0};
            [[fallthrough]];
        case ScalarType::String: case ScalarType::Handle:
            return {VJ_VALUE_HEAP_HANDLE, value_arena, payload};
        case ScalarType::Task: return {VJ_VALUE_TASK_HANDLE, task_arena, payload};
        case ScalarType::Bool: return {VJ_VALUE_BOOL, 0, payload};
        case ScalarType::Float: return {VJ_VALUE_FLOAT64, 0, payload};
        case ScalarType::Function: return {VJ_VALUE_FUNCTION_ID, value_arena, payload};
        case ScalarType::Int: return {VJ_VALUE_INT, 0, payload};
    }
    return {UINT32_MAX, 0, 0};
}

[[nodiscard]] inline bool slot_value_matches(VjValue value, ScalarType type,
    std::uint32_t value_arena, std::uint32_t task_arena) noexcept {
    const auto expected = slot_value(type, value.payload, value_arena, task_arena);
    return expected.tag != UINT32_MAX && value.tag == expected.tag &&
        value.auxiliary == expected.auxiliary &&
        (type != ScalarType::Bool || value.payload <= 1) &&
        (type != ScalarType::Void || value.payload == 0);
}

} // namespace vj::engine::cpp
#endif
