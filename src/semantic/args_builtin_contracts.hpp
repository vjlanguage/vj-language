#ifndef VJ_ARGS_BUILTIN_CONTRACTS_H
#define VJ_ARGS_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * std.args raw argv snapshot. Declarative parse/help may stay in VJ on top of
 * args(); this builtin is the process-boundary source of truth.
 */
#define VJ_ARGS_BUILTIN_CONTRACTS(X)                                                                         \
    X("_args_snapshot", VJ_BUILTIN_RET_STRING_ARRAY, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_ARGS_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_args_builtin_contracts[] = {
    VJ_ARGS_BUILTIN_CONTRACTS(VJ_ARGS_BUILTIN_SPEC_ENTRY)
};

#undef VJ_ARGS_BUILTIN_SPEC_ENTRY

static const size_t vj_args_builtin_contract_count =
    sizeof(vj_args_builtin_contracts) / sizeof(vj_args_builtin_contracts[0]);

#endif
