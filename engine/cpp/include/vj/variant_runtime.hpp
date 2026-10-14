#ifndef VJ_CPP_VARIANT_RUNTIME_HPP
#define VJ_CPP_VARIANT_RUNTIME_HPP

#include "vj/value_store.hpp"

#include <bit>

namespace vj::engine::cpp {

// These helpers are compiler identities, never source-published host names.
inline constexpr std::uint32_t variant_runtime_module = 12;
enum class VariantOperation : std::uint32_t { Construct = 1, Tag = 2, Payload = 3, Copy = 4, Is = 5 };

[[nodiscard]] inline VjStatus call_variant_runtime(ValueStore& values,
    VariantOperation operation, std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    const auto fail = [&](const char* message) {
        error = message;
        return VJ_STATUS_FAILED;
    };
    if (layout == 0 || layout > values.aggregate_layout_count())
        return fail("C++ variant helper requires a registered layout");
    if (operation == VariantOperation::Construct || operation == VariantOperation::Payload ||
        operation == VariantOperation::Is) {
        const auto tag_index = operation == VariantOperation::Construct ? 0U : 1U;
        if ((operation == VariantOperation::Construct ?
                arguments.size() != 1 && arguments.size() != 2 : arguments.size() != 2) ||
            arguments[tag_index].tag != VJ_VALUE_INT || arguments[tag_index].auxiliary != 0)
            return fail("C++ variant helper requires an exact integer discriminant");
        const auto tag = std::bit_cast<std::int64_t>(arguments[tag_index].payload);
        if (operation == VariantOperation::Is) {
            const auto actual = values.variant_tag(arguments[0], layout, error);
            if (!actual) return VJ_STATUS_FAILED;
            result = {VJ_VALUE_BOOL, 0, static_cast<std::uint64_t>(*actual == tag)};
            return VJ_STATUS_OK;
        }
        const auto value = operation == VariantOperation::Construct
            ? values.make_variant(layout, tag,
                arguments.size() == 2 ? std::optional<VjValue>(arguments[1]) : std::nullopt, error)
            : values.variant_payload(arguments[0], layout, tag, error);
        if (!value) return VJ_STATUS_FAILED;
        result = *value;
        return VJ_STATUS_OK;
    }
    if ((operation != VariantOperation::Tag && operation != VariantOperation::Copy) ||
        arguments.size() != 1)
        return fail("C++ variant helper operation or arity mismatch");
    const auto tag = values.variant_tag(arguments[0], layout, error);
    if (!tag) return VJ_STATUS_FAILED;
    if (operation == VariantOperation::Tag) {
        result = {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(*tag)};
        return VJ_STATUS_OK;
    }
    const auto copy = values.copy_value(arguments[0], error);
    if (!copy) return VJ_STATUS_FAILED;
    result = *copy;
    return VJ_STATUS_OK;
}

} // namespace vj::engine::cpp
#endif
