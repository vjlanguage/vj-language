#ifndef VJ_RE_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_RE_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Regex handles have an explicit lifecycle. Existing-handle matching and
// local text transformations are read-only; compilation, release, and the
// one-shot helper remain UNKNOWN until handle ownership is audited.
inline constexpr VJFunctionEffectMask vj_std_re_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/re.vj";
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
    if (exported_name == "test" || exported_name == "firstMatch" ||
        exported_name == "findAll" || exported_name == "replace" ||
        exported_name == "replaceAll" || exported_name == "split") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
