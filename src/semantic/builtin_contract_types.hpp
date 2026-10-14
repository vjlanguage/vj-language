#ifndef VJ_BUILTIN_CONTRACT_TYPES_H
#define VJ_BUILTIN_CONTRACT_TYPES_H

#include <array>
#include <cstddef>
#include <cstdint>
#include "vj/function_effect.hpp"

namespace vj::semantic {

enum class BuiltinContractReturnKind : std::uint8_t {
    Void,
    Bool,
    Int,
    String,
    Any,
    Object,
    AnyArray,
    StringArray,
};

enum class BuiltinContractAbiKind : std::uint8_t {
    I64,
    Pointer,
    NativeHandle,
};

enum class BuiltinContractParamKind : std::uint8_t {
    Any,
    Bool,
    Int,
    Float,
    String,
};

// Describes the observable role of a builtin call for whole-handler analysis.
// Unknown remains the conservative default: it may read or write arbitrary
// state, escape arguments, or schedule asynchronous work.
enum class BuiltinContractEffect : std::uint8_t {
    Unknown,
    HttpRequestFrameRead,
    HttpResponseTerminal,
};

// These constants preserve the contract-table macro vocabulary while their
// values are now strongly typed enum-class values.
inline constexpr auto VJ_BUILTIN_RET_BOOL = BuiltinContractReturnKind::Bool;
inline constexpr auto VJ_BUILTIN_RET_VOID = BuiltinContractReturnKind::Void;
inline constexpr auto VJ_BUILTIN_RET_INT = BuiltinContractReturnKind::Int;
inline constexpr auto VJ_BUILTIN_RET_STRING = BuiltinContractReturnKind::String;
inline constexpr auto VJ_BUILTIN_RET_ANY = BuiltinContractReturnKind::Any;
inline constexpr auto VJ_BUILTIN_RET_OBJECT = BuiltinContractReturnKind::Object;
inline constexpr auto VJ_BUILTIN_RET_ANY_ARRAY = BuiltinContractReturnKind::AnyArray;
inline constexpr auto VJ_BUILTIN_RET_STRING_ARRAY = BuiltinContractReturnKind::StringArray;

inline constexpr auto VJ_BUILTIN_ABI_I64 = BuiltinContractAbiKind::I64;
inline constexpr auto VJ_BUILTIN_ABI_PTR = BuiltinContractAbiKind::Pointer;
inline constexpr auto VJ_BUILTIN_ABI_NATIVE_HANDLE = BuiltinContractAbiKind::NativeHandle;

inline constexpr auto VJ_BUILTIN_PARAM_ANY = BuiltinContractParamKind::Any;
inline constexpr auto VJ_BUILTIN_PARAM_BOOL = BuiltinContractParamKind::Bool;
inline constexpr auto VJ_BUILTIN_PARAM_INT = BuiltinContractParamKind::Int;
inline constexpr auto VJ_BUILTIN_PARAM_FLOAT = BuiltinContractParamKind::Float;
inline constexpr auto VJ_BUILTIN_PARAM_STRING = BuiltinContractParamKind::String;

struct BuiltinContractSpec {
    const char* name;
    BuiltinContractReturnKind return_kind;
    int param_count;
    bool is_variadic;
    std::array<BuiltinContractParamKind, 6> semantic_param_kinds;
    std::array<BuiltinContractAbiKind, 6> param_kinds;
    BuiltinContractEffect effect = BuiltinContractEffect::Unknown;
    VJFunctionEffectMask function_effects = VJ_FUNCTION_EFFECT_UNKNOWN;
};

}  // namespace vj::semantic

using VJBuiltinContractReturnKind = vj::semantic::BuiltinContractReturnKind;
using VJBuiltinContractAbiKind = vj::semantic::BuiltinContractAbiKind;
using VJBuiltinContractParamKind = vj::semantic::BuiltinContractParamKind;
using VJBuiltinContractEffect = vj::semantic::BuiltinContractEffect;
using VJBuiltinContractSpec = vj::semantic::BuiltinContractSpec;

using vj::semantic::VJ_BUILTIN_ABI_I64;
using vj::semantic::VJ_BUILTIN_ABI_NATIVE_HANDLE;
using vj::semantic::VJ_BUILTIN_ABI_PTR;
using vj::semantic::VJ_BUILTIN_PARAM_ANY;
using vj::semantic::VJ_BUILTIN_PARAM_BOOL;
using vj::semantic::VJ_BUILTIN_PARAM_FLOAT;
using vj::semantic::VJ_BUILTIN_PARAM_INT;
using vj::semantic::VJ_BUILTIN_PARAM_STRING;
using vj::semantic::VJ_BUILTIN_RET_ANY;
using vj::semantic::VJ_BUILTIN_RET_ANY_ARRAY;
using vj::semantic::VJ_BUILTIN_RET_BOOL;
using vj::semantic::VJ_BUILTIN_RET_VOID;
using vj::semantic::VJ_BUILTIN_RET_INT;
using vj::semantic::VJ_BUILTIN_RET_OBJECT;
using vj::semantic::VJ_BUILTIN_RET_STRING;
using vj::semantic::VJ_BUILTIN_RET_STRING_ARRAY;

#endif
