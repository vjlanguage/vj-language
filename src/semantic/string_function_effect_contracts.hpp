#ifndef VJ_STRING_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_STRING_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Public std.string functions are local computations backed by private
// builtins. Keep this contract bound to the canonical module path and export
// name so project-local functions cannot acquire PURE metadata by imitation.
inline constexpr VJFunctionEffectMask vj_std_string_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/string.vj";
    while (!stdlib_root.empty() && stdlib_root.back() == '/') {
        stdlib_root.remove_suffix(1);
    }
    if (stdlib_root.ends_with("/std")) {
        stdlib_root.remove_suffix(4);
    }
    if (resolved_module_path.size() != stdlib_root.size() + module_suffix.size() ||
        !resolved_module_path.starts_with(stdlib_root) ||
        !resolved_module_path.ends_with(module_suffix)) {
        return VJ_FUNCTION_EFFECT_UNKNOWN;
    }

    std::size_t const separator = exported_name.rfind("::");
    if (separator != std::string_view::npos) {
        exported_name.remove_prefix(separator + 2);
    }
    if (exported_name == "byteLen" || exported_name == "allAsciiIn" ||
        exported_name == "len" || exported_name == "str" ||
        exported_name == "strFloat" || exported_name == "callableName" ||
        exported_name == "concat" || exported_name == "substring" ||
        exported_name == "indexOf" || exported_name == "replace" ||
        exported_name == "toUpper" || exported_name == "toLower" ||
        exported_name == "normalize" || exported_name == "normalizeNfc" ||
        exported_name == "trim" || exported_name == "hasText" ||
        exported_name == "split" || exported_name == "startsWith" ||
        exported_name == "endsWith" || exported_name == "contains" ||
        exported_name == "isEmptyOrNullLiteral" ||
        exported_name == "isNullLiteral" || exported_name == "nullLiteral") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
