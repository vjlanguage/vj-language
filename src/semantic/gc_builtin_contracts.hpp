#ifndef VJ_GC_BUILTIN_CONTRACTS_H
#define VJ_GC_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * Stable GC diagnostic metric lookup for std.gc (VJLANG-LT-023.3).
 * Metric IDs are defined in include/vj/gc_diagnostics.hpp.
 */
#define VJ_GC_BUILTIN_CONTRACTS(X)                                                                         \
    X("_gc_metric", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                              \
    X("_gc_export_report", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_GC_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_gc_builtin_contracts[] = {
    VJ_GC_BUILTIN_CONTRACTS(VJ_GC_BUILTIN_SPEC_ENTRY)
};

#undef VJ_GC_BUILTIN_SPEC_ENTRY

static const size_t vj_gc_builtin_contract_count =
    sizeof(vj_gc_builtin_contracts) / sizeof(vj_gc_builtin_contracts[0]);

#endif
