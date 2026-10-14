#ifndef VJ_COLLECTIONS_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_COLLECTIONS_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// Collection handles are mutable runtime-owned state. Only read-only
// observations are classified here; creation, updates, and release remain
// UNKNOWN until their ownership and concurrent-access contracts are audited.
inline constexpr VJFunctionEffectMask vj_std_collections_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/collections.vj";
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
    if (exported_name == "typedMapGet" || exported_name == "typedMapTryGet" ||
        exported_name == "typedMapGetOr" || exported_name == "typedMapHas" ||
        exported_name == "typedMapLen" || exported_name == "typedMapSize" ||
        exported_name == "typedMapKeys" || exported_name == "typedMapValues" ||
        exported_name == "typedMapEntries" || exported_name == "typedMapEqual" ||
        exported_name == "typedSetHas" || exported_name == "typedSetLen" ||
        exported_name == "typedSetSize" || exported_name == "typedSetValues" ||
        exported_name == "typedSetEqual" || exported_name == "mapGet" ||
        exported_name == "mapHas" || exported_name == "mapSize" ||
        exported_name == "mapKeys" || exported_name == "mapValues" ||
        exported_name == "setHas" || exported_name == "setSize" ||
        exported_name == "setValues" || exported_name == "vecGet" ||
        exported_name == "vecSize" || exported_name == "vecContains" ||
        exported_name == "vecCapacity") {
        return VJ_FUNCTION_EFFECT_PURE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
