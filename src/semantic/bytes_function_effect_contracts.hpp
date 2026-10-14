#ifndef VJ_BYTES_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_BYTES_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Public std.bytes operations are local GC-managed value transformations or
// observations. The in-place set operation remains UNKNOWN until its aliasing
// and ownership contract is audited independently.
inline constexpr VJFunctionEffectMask vj_std_bytes_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/bytes.vj";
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
    if (exported_name == "fromString" || exported_name == "fromBase64" ||
        exported_name == "fromHex" || exported_name == "alloc" || exported_name == "len" ||
        exported_name == "isBytes" || exported_name == "get" || exported_name == "slice" ||
        exported_name == "concat" || exported_name == "equals" || exported_name == "toString" ||
        exported_name == "toBase64" || exported_name == "toHex") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
