#ifndef VJ_CPP_ARRAY_RUNTIME_HPP
#define VJ_CPP_ARRAY_RUNTIME_HPP

#include "vj/value_store.hpp"
#include <limits>

namespace vj::engine::cpp {

inline constexpr std::uint32_t array_runtime_module = 4;
enum class ArrayOperation : std::uint32_t {
    Construct = 1, Read = 2, Write = 3, Copy = 4, Length = 5, Append = 6, BorrowRead = 7, Extend = 8,
};

// Compiler-owned identities; the layout argument is always a checked array type.
template <ArrayOperation operation>
[[nodiscard]] inline VjStatus call_array_operation(ValueStore& values,
    std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) {
        error = message;
        return VJ_STATUS_FAILED;
    };
    if (layout == 0 || layout > values.aggregate_layout_count())
        return fail("C++ array helper requires a registered layout");
    if (operation == ArrayOperation::Construct) {
        const auto value = values.make_typed_array(layout, arguments, error);
        if (!value) return VJ_STATUS_FAILED;
        result = *value;
        return VJ_STATUS_OK;
    }
    std::size_t expected = 0;
    switch (operation) {
    case ArrayOperation::Copy: case ArrayOperation::Length: expected = 1; break;
    case ArrayOperation::Read: case ArrayOperation::BorrowRead:
    case ArrayOperation::Append: case ArrayOperation::Extend: expected = 2; break;
    case ArrayOperation::Write: expected = 3; break;
    default: return fail("C++ array helper operation is invalid");
    }
    if (arguments.size() != expected) return fail("C++ array helper argument count mismatch");
    const auto actual = values.array_layout(arguments[0], error);
    if (!actual) return VJ_STATUS_FAILED;
    if (*actual != layout) return fail("C++ array helper layout mismatch");
    if (operation == ArrayOperation::Copy) {
        const auto copy = values.copy_value(arguments[0], error);
        if (!copy) return VJ_STATUS_FAILED;
        result = *copy;
    } else if (operation == ArrayOperation::Length) {
        const auto length = values.array_length(arguments[0], error);
        if (!length) return VJ_STATUS_FAILED;
        if (*length > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return fail("C++ array length exceeds the language integer range");
        result = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(*length)};
    } else if (operation == ArrayOperation::Append || operation == ArrayOperation::Extend) {
        auto updated = arguments[0];
        if (operation == ArrayOperation::Extend) {
            if (!values.array_extend(updated, arguments[1], error)) return VJ_STATUS_FAILED;
            result = updated;
            return VJ_STATUS_OK;
        }
        if (!values.array_append(updated, arguments[1], error)) return VJ_STATUS_FAILED;
        result = updated;
    } else {
        if (arguments[1].tag != VJ_VALUE_INT || arguments[1].auxiliary != 0 ||
            arguments[1].payload > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
            arguments[1].payload > std::numeric_limits<std::size_t>::max())
            return fail("C++ array index requires a nonnegative language integer");
        const auto index = static_cast<std::size_t>(arguments[1].payload);
        if (operation == ArrayOperation::Read || operation == ArrayOperation::BorrowRead) {
            const auto value = operation == ArrayOperation::BorrowRead
                ? values.inspect_array_element(arguments[0], index, error)
                : values.array_get(arguments[0], index, error);
            if (!value) return VJ_STATUS_FAILED;
            result = *value;
        } else {
            auto updated = arguments[0];
            if (!values.array_set(updated, index, arguments[2], error)) return VJ_STATUS_FAILED;
            result = updated;
        }
    }
    return VJ_STATUS_OK;
}

// Dynamic ingress and admitted compiled leaves share this one semantic owner.
[[nodiscard]] inline VjStatus call_array_runtime(ValueStore& values,
    ArrayOperation operation, std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    switch (operation) {
    case ArrayOperation::Construct: return call_array_operation<ArrayOperation::Construct>(values, layout, arguments, result, error);
    case ArrayOperation::Read: return call_array_operation<ArrayOperation::Read>(values, layout, arguments, result, error);
    case ArrayOperation::Write: return call_array_operation<ArrayOperation::Write>(values, layout, arguments, result, error);
    case ArrayOperation::Copy: return call_array_operation<ArrayOperation::Copy>(values, layout, arguments, result, error);
    case ArrayOperation::Length: return call_array_operation<ArrayOperation::Length>(values, layout, arguments, result, error);
    case ArrayOperation::Append: return call_array_operation<ArrayOperation::Append>(values, layout, arguments, result, error);
    case ArrayOperation::Extend: return call_array_operation<ArrayOperation::Extend>(values, layout, arguments, result, error);
    case ArrayOperation::BorrowRead: return call_array_operation<ArrayOperation::BorrowRead>(values, layout, arguments, result, error);
    }
    error.clear();
    error = layout == 0 || layout > values.aggregate_layout_count()
        ? "C++ array helper requires a registered layout"
        : "C++ array helper operation is invalid";
    return VJ_STATUS_FAILED;
}

} // namespace vj::engine::cpp
#endif
