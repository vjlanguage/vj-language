#ifndef VJ_STRING_BUILTIN_CONTRACTS_H
#define VJ_STRING_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

#define VJ_STRING_BUILTIN_CONTRACTS(X)                                                                       \
    X("_string_str", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_str_float", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_FLOAT, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_callable_name", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_concat", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_concat_parts", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_substring", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_index_of", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_replace", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_to_upper", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_to_lower", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_trim", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_normalize", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_split", VJ_BUILTIN_RET_STRING_ARRAY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_starts_with", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_ends_with", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_string_contains", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

static const VJBuiltinContractSpec vj_string_builtin_contracts[] = {
#define VJ_STRING_BUILTIN_ROW(name, ret_kind, param_count, p0, p1, p2, p3, p4, p5, a0, a1, a2, a3, a4, a5) \
    { name, ret_kind, param_count, false, { p0, p1, p2, p3, p4, p5 }, { a0, a1, a2, a3, a4, a5 }, \
      VJBuiltinContractEffect::Unknown, VJ_FUNCTION_EFFECT_PURE },
    VJ_STRING_BUILTIN_CONTRACTS(VJ_STRING_BUILTIN_ROW)
#undef VJ_STRING_BUILTIN_ROW
};

static const size_t vj_string_builtin_contract_count =
    sizeof(vj_string_builtin_contracts) / sizeof(vj_string_builtin_contracts[0]);

#endif
