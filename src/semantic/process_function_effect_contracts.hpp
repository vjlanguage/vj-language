#ifndef VJ_PROCESS_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_PROCESS_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Public std.process wrappers retain the effect of their owning native
// operation only where the blocking boundary is explicit. Other process
// operations remain UNKNOWN until their lifecycle and scheduling contracts
// are audited independently.
inline constexpr VJFunctionEffectMask vj_std_process_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/process.vj";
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
    if (exported_name == "waitFor") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
