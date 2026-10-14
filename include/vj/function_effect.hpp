/**
 * @file function_effect.hpp
 * @brief Explicit function-effect metadata carried by semantic and IR owners.
 */

#ifndef VJ_FUNCTION_EFFECT_HPP
#define VJ_FUNCTION_EFFECT_HPP

#include <cstdint>

// A zero mask means that the owner has not supplied an effect contract. It is
// intentionally conservative and must not be interpreted as pure.
enum VJFunctionEffect : std::uint32_t {
    VJ_FUNCTION_EFFECT_UNKNOWN = 0,
    VJ_FUNCTION_EFFECT_PURE = 1u << 0,
    VJ_FUNCTION_EFFECT_MUTATING = 1u << 1,
    VJ_FUNCTION_EFFECT_BLOCKING = 1u << 2,
    VJ_FUNCTION_EFFECT_ASYNC = 1u << 3,
    VJ_FUNCTION_EFFECT_UNSAFE_NATIVE = 1u << 4,
    VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING = 1u << 5,
};

using VJFunctionEffectMask = std::uint32_t;

[[nodiscard]] constexpr bool vj_function_effect_has(VJFunctionEffectMask mask,
                                                      VJFunctionEffect effect) noexcept {
    return (mask & static_cast<VJFunctionEffectMask>(effect)) != 0;
}

[[nodiscard]] constexpr bool vj_function_effect_is_known(VJFunctionEffectMask mask) noexcept {
    return mask != VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
