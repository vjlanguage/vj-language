#pragma once

#include "vj/checked_value_layout.hpp"
#include <cstdint>

namespace vj::engine::cpp {

// Runtime plans retain only the fields consumed by native admission and
// execution. Frame slots are derived from the checked frame when an execution
// image is materialized, rather than copied into every candidate instruction.
struct ComponentNativeInstruction final {
    enum class Kind : std::uint8_t { Invalid, Boundary, DirectCall,
        StoreLocal, LoadLocal, LoadGlobal, ScalarConstant, FunctionConstant,
        ScalarBinary, FloatBinary, AggregateCopy, NonallocatingPlan,
        InlineString, ScalarUnary, Count };
    enum class Binary : std::uint8_t { None, AddInt, SubtractInt,
        MultiplyInt, LessThanInt, EqualInt, EqualBool, AddFloat,
        SubtractFloat, MultiplyFloat, DivideFloat, LessThanFloat,
        EqualFloat, Count };
    // Count is an admission bound, never a serialized instruction tag.
    // Invalid denotes unavailable native acceleration and remains a legal tag.
    [[nodiscard]] constexpr bool valid_tags() const noexcept {
        return static_cast<std::uint8_t>(kind) < static_cast<std::uint8_t>(Kind::Count) &&
               static_cast<std::uint8_t>(binary) < static_cast<std::uint8_t>(Binary::Count);
    }
    Kind kind = Kind::Invalid;
    Binary binary = Binary::None;
    std::uint32_t result = UINT32_MAX;
    std::uint32_t left = UINT32_MAX;
    std::uint32_t right = UINT32_MAX;
    std::uint32_t target = UINT32_MAX;
};

static_assert(sizeof(ComponentNativeInstruction) <= 20,
    "candidate native instruction records must not retain derived frame slots");

// Authenticated execution images preserve the full frame relation on disk.
// This larger record is transient artifact metadata, not candidate-plan state.
struct ComponentNativeInstructionImageRecord final {
    using Kind = ComponentNativeInstruction::Kind;
    using Binary = ComponentNativeInstruction::Binary;
    [[nodiscard]] constexpr bool valid_tags() const noexcept {
        return static_cast<std::uint8_t>(kind) < static_cast<std::uint8_t>(ComponentNativeInstruction::Kind::Count) &&
               static_cast<std::uint8_t>(binary) < static_cast<std::uint8_t>(ComponentNativeInstruction::Binary::Count);
    }
    Kind kind = Kind::Invalid;
    Binary binary = Binary::None;
    std::uint32_t result = UINT32_MAX;
    std::uint32_t left = UINT32_MAX;
    std::uint32_t right = UINT32_MAX;
    std::uint32_t target = UINT32_MAX;
    std::uint32_t result_binding = UINT32_MAX;
    std::uint32_t left_binding = UINT32_MAX;
    std::uint32_t right_binding = UINT32_MAX;
    NativeValueSlot result_slot;
    NativeValueSlot left_slot;
    NativeValueSlot right_slot;
};

} // namespace vj::engine::cpp
