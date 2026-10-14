#ifndef VJ_OBJECT_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_OBJECT_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Only local object observations and narrowing are classified here. Object
// creation and in-place updates remain UNKNOWN until their ownership contract
// is audited independently.
inline constexpr VJFunctionEffectMask vj_std_object_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/object.vj";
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
    if (exported_name == "asObject" || exported_name == "get" || exported_name == "has" ||
        exported_name == "keys" || exported_name == "keyCount") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
