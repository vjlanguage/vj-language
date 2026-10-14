#ifndef VJ_PATH_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_PATH_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Public std.path functions are ordinary VJ wrappers around the private path
// builtins. Their effect is owned by this trusted module/export contract, so a
// project-local function cannot acquire metadata by copying an export name.
inline constexpr VJFunctionEffectMask vj_std_path_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/path.vj";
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

    if (exported_name == "normalize" || exported_name == "join" ||
        exported_name == "relative" || exported_name == "dirname" ||
        exported_name == "basename" || exported_name == "extension" ||
        exported_name == "stem" || exported_name == "withExtension" ||
        exported_name == "isAbsolute" || exported_name == "isRelative" ||
        exported_name == "hasExtension" || exported_name == "equals" ||
        exported_name == "startsWith" || exported_name == "validate") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
