#ifndef VJ_CPP_LANGUAGE_RUNTIME_HPP
#define VJ_CPP_LANGUAGE_RUNTIME_HPP
#include "vj/compiler_host_contract.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include "vj/integer_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/variant_runtime.hpp"
#include "vj/template_float_format.hpp"
#include <array>
#include <bit>
#include <charconv>

namespace vj::engine::cpp {
// These operations are emitted by checked lowering, without a source host
// declaration. Their argument and layout contracts belong to the language.
inline constexpr std::uint32_t language_value_module = 2;
[[nodiscard]] inline bool language_runtime_module(std::uint32_t module) noexcept {
    return module == language_value_module || module == integer_runtime_module ||
        module == optional_runtime_module || module == variant_runtime_module;
}
inline VjStatus call_language_runtime(ValueStore& values, std::uint32_t module,
    std::uint32_t ordinal, std::uint32_t result_word,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    using Identity = VJCompilerHostIdentity;
    if (module == integer_runtime_module) {
        const auto operation = static_cast<IntegerOperation>(ordinal);
        const auto expected = floating_numeric_operation(operation) ? VJ_CPP_SCALAR_FLOAT : VJ_CPP_SCALAR_INT;
        if (result_word != expected) {
            error = "C++ numeric primitive result type mismatch"; return VJ_STATUS_FAILED;
        }
        return call_integer_runtime(
            operation,
            arguments, result, error);
    }
    if (module == optional_runtime_module)
        return call_optional_runtime(values,
            static_cast<OptionalOperation>(ordinal), result_word,
            arguments, result, error);
    if (module == variant_runtime_module)
        return call_variant_runtime(values,
            static_cast<VariantOperation>(ordinal), result_word,
            arguments, result, error);
    if (module == language_value_module && ordinal == static_cast<std::uint32_t>(Identity::StringFloatToString)) {
        if (arguments.size() != 1 || arguments[0].tag != VJ_VALUE_FLOAT64 ||
            result_word != static_cast<std::uint32_t>(VJCompilerHostType::String)) {
            error = "C++ float string conversion signature mismatch"; return VJ_STATUS_FAILED;
        }
        const auto formatted = format_template_float(std::bit_cast<double>(arguments[0].payload));
        if (!formatted) { error = "float formatting failed"; return VJ_STATUS_FAILED; }
        const auto text = values.make_string(*formatted, error);
        if (!text) return VJ_STATUS_FAILED;
        result = *text;
        return VJ_STATUS_OK;
    }
    if (module == language_value_module && ordinal == static_cast<std::uint32_t>(Identity::StringIntegerToString)) {
        if (arguments.size() != 1 || arguments[0].tag != VJ_VALUE_INT ||
            result_word != static_cast<std::uint32_t>(VJCompilerHostType::String)) {
            error = "C++ integer string conversion signature mismatch"; return VJ_STATUS_FAILED;
        }
        std::array<char, 32> buffer{};
        const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
            std::bit_cast<std::int64_t>(arguments[0].payload));
        if (converted.ec != std::errc{}) { error = "integer formatting failed"; return VJ_STATUS_FAILED; }
        const auto text = values.make_string({buffer.data(), static_cast<std::size_t>(converted.ptr - buffer.data())}, error);
        if (!text) return VJ_STATUS_FAILED;
        result = *text;
        return VJ_STATUS_OK;
    }
    if (module == language_value_module && ordinal == static_cast<std::uint32_t>(Identity::StringConcat)) {
        if (arguments.size() != 2 || result_word != static_cast<std::uint32_t>(VJCompilerHostType::String)) {
            error = "C++ String concatenation primitive signature mismatch";
            return VJ_STATUS_FAILED;
        }
        const auto joined = values.concatenate_strings(
            arguments[0], arguments[1], error);
        if (!joined) return VJ_STATUS_FAILED;
        result = *joined;
        return VJ_STATUS_OK;
    }
    if (module == language_value_module && ordinal == static_cast<std::uint32_t>(Identity::StringCompare)) {
        if (arguments.size() != 2 || result_word != static_cast<std::uint32_t>(VJCompilerHostType::Int)) {
            error = "C++ String ordering primitive signature mismatch";
            return VJ_STATUS_FAILED;
        }
        const auto left = values.string_view(arguments[0], error);
        if (!left) return VJ_STATUS_FAILED;
        const auto right = values.string_view(arguments[1], error);
        if (!right) return VJ_STATUS_FAILED;
        const auto ordering = left->compare(*right);
        const std::int64_t normalized = ordering < 0 ? -1 : ordering > 0 ? 1 : 0;
        result = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(normalized)};
        return VJ_STATUS_OK;
    }
    if (module == language_value_module) {
        if (arguments.size() != 2 || result_word != static_cast<std::uint32_t>(VJCompilerHostType::Bool) ||
            (ordinal != static_cast<std::uint32_t>(Identity::StringEqual) &&
             ordinal != static_cast<std::uint32_t>(Identity::StringNotEqual))) {
            error = "C++ String comparison primitive signature mismatch";
            return VJ_STATUS_FAILED;
        }
        const auto equal = values.strings_equal(arguments[0], arguments[1], error);
        if (!equal) return VJ_STATUS_FAILED;
        const bool compared = ordinal == static_cast<std::uint32_t>(Identity::StringEqual)
            ? *equal : !*equal;
        result = {VJ_VALUE_BOOL, 0, compared ? 1U : 0U};
        return VJ_STATUS_OK;
    }
    error = "Unknown checked language runtime module";
    return VJ_STATUS_FAILED;
}
} // namespace vj::engine::cpp
#endif
