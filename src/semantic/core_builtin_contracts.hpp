#ifndef VJ_CORE_BUILTIN_CONTRACTS_H
#define VJ_CORE_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

// Core collection/string builtins are registered by the VM rather than by a
// feature-specific stdlib contract family.  They still need the same checked
// ABI description when the minimal native tier declares only referenced
// runtime calls.
#define VJ_CORE_BUILTIN_CONTRACTS(X)                                                                  \
    X("assert", VJ_BUILTIN_RET_VOID, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_new", VJ_BUILTIN_RET_ANY_ARRAY, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_new_sized", VJ_BUILTIN_RET_ANY_ARRAY, 1, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_reserve", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_push", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_pop", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_get", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_get_at", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_set", VJ_BUILTIN_RET_ANY_ARRAY, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_contains", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_sort", VJ_BUILTIN_RET_ANY_ARRAY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_reverse", VJ_BUILTIN_RET_ANY_ARRAY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_len", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_string_len", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_array_concat", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                        \
    X("_closure_pack_owned", VJ_BUILTIN_RET_OBJECT, 4, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

static const VJBuiltinContractSpec vj_core_builtin_contracts[] = {
#define VJ_CORE_BUILTIN_ROW(name, ret_kind, param_count, p0, p1, p2, p3, p4, p5, a0, a1, a2, a3, a4, a5) \
    { name, ret_kind, param_count, false, { p0, p1, p2, p3, p4, p5 }, { a0, a1, a2, a3, a4, a5 } },
    VJ_CORE_BUILTIN_CONTRACTS(VJ_CORE_BUILTIN_ROW)
#undef VJ_CORE_BUILTIN_ROW
};

static const size_t vj_core_builtin_contract_count =
    sizeof(vj_core_builtin_contracts) / sizeof(vj_core_builtin_contracts[0]);

#endif
