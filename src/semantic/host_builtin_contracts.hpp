#ifndef VJ_HOST_BUILTIN_CONTRACTS_H
#define VJ_HOST_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * std.host raylib Phase A surface (HOST-001..003): window/gfx/input/audio.
 * Handles travel as any/i64. Library retention: raylib now; libuv + CAF next.
 */
#define VJ_HOST_BUILTIN_CONTRACTS(X)                                                                         \
    X("_host_create_window", VJ_BUILTIN_RET_ANY, 4, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_poll_events", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_begin_frame", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_clear", VJ_BUILTIN_RET_BOOL, 5, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_end_frame", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_close", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_is_window", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_poll_input", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_key_down", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_mouse_x", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_mouse_y", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_open_audio", VJ_BUILTIN_RET_ANY, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_queue_tone", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_close_audio", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_host_is_audio", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_HOST_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3,  \
                                   p4, p5)                                                                   \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_host_builtin_contracts[] = {
    VJ_HOST_BUILTIN_CONTRACTS(VJ_HOST_BUILTIN_SPEC_ENTRY)};

#undef VJ_HOST_BUILTIN_SPEC_ENTRY

static const size_t vj_host_builtin_contract_count =
    sizeof(vj_host_builtin_contracts) / sizeof(vj_host_builtin_contracts[0]);

#endif
