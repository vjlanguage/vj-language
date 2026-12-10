#ifndef VJ_CPP_OPTIONAL_RUNTIME_HPP
#define VJ_CPP_OPTIONAL_RUNTIME_HPP
#include "vj/value_store.hpp"

namespace vj::engine::cpp {
inline constexpr std::uint32_t optional_runtime_module = 8;
enum class OptionalOperation : std::uint32_t { None = 1, Wrap = 2, HasValue = 3, Unwrap = 4, Undefined = 5 };

inline VjStatus call_optional_runtime(ValueStore& values, OptionalOperation operation,
    std::uint32_t inner_identity, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return VJ_STATUS_FAILED; };
    // Identity zero represents the canonical null literal, with no payload type.
    if (operation == OptionalOperation::None && inner_identity == 0 && arguments.empty()) {
        result = {VJ_VALUE_NULL, 0, 0};
        return VJ_STATUS_OK;
    }
    if (inner_identity < 1)
        return fail("C++ optional runtime inner identity is invalid");
    if (inner_identity > 6 && inner_identity - 6 > values.aggregate_layout_count())
        return fail("C++ optional aggregate has an unknown checked layout");
    if (operation == OptionalOperation::None) {
        if (!arguments.empty()) return fail("C++ optional None requires no arguments");
        result = {VJ_VALUE_NULL, 0, 0};
        return VJ_STATUS_OK;
    }
    if (inner_identity == 6) {
        if (arguments.size() != 1)
            return fail("C++ dynamic optional argument count mismatch");
        if (operation != OptionalOperation::Wrap && operation != OptionalOperation::HasValue &&
            operation != OptionalOperation::Unwrap)
            return fail("C++ dynamic optional operation is invalid");
        const VjValue value = arguments[0];
        if (value.tag == VJ_VALUE_NULL) {
            if (value.auxiliary != 0 || value.payload != 0)
                return fail("C++ dynamic optional has malformed absence");
            if (operation == OptionalOperation::Unwrap)
                return fail("C++ dynamic optional operation requires a present value");
            result = operation == OptionalOperation::HasValue
                ? VjValue{VJ_VALUE_BOOL, 0, 0} : value;
            return VJ_STATUS_OK;
        }
        const auto checked = values.copy_value(value, error);
        if (!checked) return VJ_STATUS_FAILED;
        result = operation == OptionalOperation::HasValue
            ? VjValue{VJ_VALUE_BOOL, 0, 1} : *checked;
        return VJ_STATUS_OK;
    }
    // Reference optionals retain their ordinary checked handles when present.
    // Absence is canonical Null; validate present handles through their owner.
    if (inner_identity > 3) {
        if (arguments.size() != 1)
            return fail("C++ reference optional argument count mismatch");
        if (operation != OptionalOperation::Wrap && operation != OptionalOperation::HasValue &&
            operation != OptionalOperation::Unwrap)
            return fail("C++ reference optional operation is invalid");
        const VjValue value = arguments[0];
        if (value.tag == VJ_VALUE_NULL) {
            if (value.auxiliary != 0 || value.payload != 0)
                return fail("C++ reference optional has malformed absence");
            if (operation != OptionalOperation::HasValue)
                return fail("C++ reference optional operation requires a present value");
            result = {VJ_VALUE_BOOL, 0, 0};
            return VJ_STATUS_OK;
        }
        if (inner_identity == 4) {
            if (!values.string_view(value, error)) return VJ_STATUS_FAILED;
        } else if (inner_identity == 5) {
            if (!values.bytes_view(value, error)) return VJ_STATUS_FAILED;
        } else {
            const auto layout = values.aggregate_layout(value, error);
            if (!layout) return VJ_STATUS_FAILED;
            if (*layout != inner_identity - 6)
                return fail("C++ optional aggregate has a different checked layout");
        }
        result = operation == OptionalOperation::HasValue
            ? VjValue{VJ_VALUE_BOOL, 0, 1} : value;
        return VJ_STATUS_OK;
    }
    const auto kind = static_cast<ValueKind>(inner_identity - 1);
    if (arguments.size() != 1) return fail("C++ optional runtime argument count mismatch");
    if (operation == OptionalOperation::Wrap) {
        if (arguments[0].tag == VJ_VALUE_NULL)
            return fail("C++ optional Wrap requires a present scalar");
        const auto boxed = values.make_optional_scalar(kind, arguments[0], error);
        if (!boxed) return VJ_STATUS_FAILED;
        result = *boxed;
        return VJ_STATUS_OK;
    }
    if (operation != OptionalOperation::HasValue && operation != OptionalOperation::Unwrap)
        return fail("C++ optional runtime operation is invalid");
    const auto payload = values.optional_scalar_value(kind, arguments[0], error);
    if (!payload) return VJ_STATUS_FAILED;
    if (operation == OptionalOperation::HasValue) {
        result = {VJ_VALUE_BOOL, 0, payload->tag != VJ_VALUE_NULL ? 1U : 0U};
        return VJ_STATUS_OK;
    }
    if (payload->tag == VJ_VALUE_NULL) return fail("C++ optional unwrap requires a present value");
    result = *payload;
    return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif
