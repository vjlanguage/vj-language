#pragma once

#include "vj/checked_value_layout.hpp"
#include <cstdint>

namespace vj::engine::cpp {

// The process-independent native instruction record is also the runtime
// record.  Keeping one representation avoids decoding an authenticated image
// into a second per-instruction vector during ordinary artifact startup.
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
    std::uint32_t result_binding = UINT32_MAX;
    std::uint32_t left_binding = UINT32_MAX;
    std::uint32_t right_binding = UINT32_MAX;
    NativeValueSlot result_slot;
    NativeValueSlot left_slot;
    NativeValueSlot right_slot;
};

} // namespace vj::engine::cpp
