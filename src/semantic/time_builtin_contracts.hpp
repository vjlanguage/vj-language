#ifndef VJ_TIME_BUILTIN_CONTRACTS_H
#define VJ_TIME_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

// Sleeping is a synchronous wait. Keep the effect on the private builtin so
// direct semantic calls and the trusted public std.time wrapper share one
// source-owned contract.
static const VJBuiltinContractSpec vj_time_builtin_contracts[] = {
    {"_time_sleep",
     VJ_BUILTIN_RET_VOID,
     1,
     false,
     {VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT},
     {VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64},
     VJBuiltinContractEffect::Unknown,
     VJ_FUNCTION_EFFECT_BLOCKING},
};

static const size_t vj_time_builtin_contract_count =
    sizeof(vj_time_builtin_contracts) / sizeof(vj_time_builtin_contracts[0]);

#endif
