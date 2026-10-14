#ifndef VJ_MATH_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_MATH_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Deterministic public std.math operations are local computations. The
// process-global random-state operations intentionally remain UNKNOWN until
// their mutation owner is specified.
inline constexpr VJFunctionEffectMask vj_std_math_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/math.vj";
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
    if (exported_name == "sin" || exported_name == "cos" || exported_name == "tan" ||
        exported_name == "sqrt" || exported_name == "pow" || exported_name == "abs" ||
        exported_name == "absInt" || exported_name == "floor" || exported_name == "ceil" ||
        exported_name == "round" || exported_name == "ln" || exported_name == "log10" ||
        exported_name == "log2" || exported_name == "exp" || exported_name == "min" ||
        exported_name == "max" || exported_name == "atan" || exported_name == "asin" ||
        exported_name == "acos") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
