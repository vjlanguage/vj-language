#ifndef VJ_PATH_BUILTIN_CONTRACTS_H
#define VJ_PATH_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * Lexical path operations exposed by std.path. Filesystem-aware resolution,
 * permission handling, and temporary resources deliberately remain separate
 * contracts so their error and security semantics can be specified first.
 */
#define VJ_PATH_BUILTIN_CONTRACTS(X)                                                                         \
    X("_path_normalize", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_join", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_relative", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_dirname", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_basename", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_extension", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_stem", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_with_extension", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_is_absolute", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_is_relative", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_has_extension", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_equals", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                      \
    X("_path_starts_with", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                     \
    X("_path_validate", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_PURE)                                     \
    X("_path_resolve_within", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                  \
    X("_path_resolve_symlinks", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)

#define VJ_PATH_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5, effects) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 }, \
      VJBuiltinContractEffect::Unknown, effects },

static const VJBuiltinContractSpec vj_path_builtin_contracts[] = {
    VJ_PATH_BUILTIN_CONTRACTS(VJ_PATH_BUILTIN_SPEC_ENTRY)
};

#undef VJ_PATH_BUILTIN_SPEC_ENTRY

static const size_t vj_path_builtin_contract_count =
    sizeof(vj_path_builtin_contracts) / sizeof(vj_path_builtin_contracts[0]);

#endif
