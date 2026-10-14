#ifndef VJ_CPP_RECORD_RUNTIME_HPP
#define VJ_CPP_RECORD_RUNTIME_HPP

#include "vj/value_store.hpp"

#include <limits>

namespace vj::engine::cpp {

// Compiler-owned runtime helpers. Source names cannot publish these identities.
inline constexpr std::uint32_t record_runtime_module = 3;
enum class RecordOperation : std::uint32_t { Construct = 1, Read = 2, Write = 3, Copy = 4, BorrowRead = 5 };

template <RecordOperation operation>
[[nodiscard]] inline VjStatus call_record_operation(ValueStore& values,
    std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    const auto fail = [&](const char* message) {
        error = message;
        return VJ_STATUS_FAILED;
    };
    if (layout == 0 || layout > values.aggregate_layout_count())
        return fail("C++ record helper requires a registered layout");
    if (operation == RecordOperation::Construct) {
        const auto constructed = values.make_record(layout, arguments, error);
        if (!constructed) return VJ_STATUS_FAILED;
        result = *constructed;
        return VJ_STATUS_OK;
    }
    if (operation == RecordOperation::Copy) {
        if (arguments.size() != 1) return fail("C++ record copy argument count mismatch");
        const auto actual = values.record_layout(arguments[0], error);
        if (!actual) return VJ_STATUS_FAILED;
        if (*actual != layout) return fail("C++ record copy layout mismatch");
        const auto copy = values.copy_value(arguments[0], error);
        if (!copy) return VJ_STATUS_FAILED;
        result = *copy;
        return VJ_STATUS_OK;
    }
    const bool read = operation == RecordOperation::Read || operation == RecordOperation::BorrowRead;
    const auto count = read ? 2U : 3U;
    if ((!read && operation != RecordOperation::Write) ||
        arguments.size() != count || arguments[1].tag != VJ_VALUE_INT ||
        arguments[1].auxiliary != 0 ||
        arguments[1].payload > std::numeric_limits<std::size_t>::max())
        return fail("C++ record field helper signature mismatch");
    const auto index = static_cast<std::size_t>(arguments[1].payload);
    if (read) {
        const auto field = operation == RecordOperation::BorrowRead
            ? values.inspect_record_field(arguments[0], layout, index, error)
            : values.record_get(arguments[0], layout, index, error);
        if (!field) return VJ_STATUS_FAILED;
        result = *field;
    } else {
        auto updated = arguments[0];
        if (!values.record_set(updated, layout, index, arguments[2], error))
            return VJ_STATUS_FAILED;
        result = updated;
    }
    return VJ_STATUS_OK;
}

// Dynamic ingress and admitted compiled leaves share this one semantic owner.
[[nodiscard]] inline VjStatus call_record_runtime(ValueStore& values,
    RecordOperation operation, std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    switch (operation) {
    case RecordOperation::Construct: return call_record_operation<RecordOperation::Construct>(values, layout, arguments, result, error);
    case RecordOperation::Read: return call_record_operation<RecordOperation::Read>(values, layout, arguments, result, error);
    case RecordOperation::Write: return call_record_operation<RecordOperation::Write>(values, layout, arguments, result, error);
    case RecordOperation::Copy: return call_record_operation<RecordOperation::Copy>(values, layout, arguments, result, error);
    case RecordOperation::BorrowRead: return call_record_operation<RecordOperation::BorrowRead>(values, layout, arguments, result, error);
    }
    error = layout == 0 || layout > values.aggregate_layout_count()
        ? "C++ record helper requires a registered layout"
        : "C++ record field helper signature mismatch";
    return VJ_STATUS_FAILED;
}

} // namespace vj::engine::cpp
#endif
