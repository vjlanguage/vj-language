#ifndef VJ_PROCESS_BUILTIN_CONTRACTS_H
#define VJ_PROCESS_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * Argv-only process operations exposed by std.process. Shell-string defaults
 * are intentionally absent from this surface. Process handles and argument
 * arrays travel through the i64/any ABI on the native path.
 */
#define VJ_PROCESS_BUILTIN_CONTRACTS(X)                                                                      \
    X("_process_spawn", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_spawn_channel", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_channel_send_frame", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_channel_receive_frame", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_has_channel", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_run", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_wait_for", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                                                                \
      VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE)                                       \
    X("_process_close", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_terminate", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_kill", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_is_process", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_exit", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)                                   \
    X("_process_on_unhandled_rejection", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY,                     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                    \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_FUNCTION_EFFECT_UNKNOWN)

#define VJ_PROCESS_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5, effects) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 }, VJBuiltinContractEffect::Unknown, effects },

static const VJBuiltinContractSpec vj_process_builtin_contracts[] = {
    VJ_PROCESS_BUILTIN_CONTRACTS(VJ_PROCESS_BUILTIN_SPEC_ENTRY)
};

#undef VJ_PROCESS_BUILTIN_SPEC_ENTRY

static const size_t vj_process_builtin_contract_count =
    sizeof(vj_process_builtin_contracts) / sizeof(vj_process_builtin_contracts[0]);

#endif
