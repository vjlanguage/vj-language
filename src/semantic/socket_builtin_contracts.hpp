#ifndef VJ_SOCKET_BUILTIN_CONTRACTS_H
#define VJ_SOCKET_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * std.socket foundation surface. Addresses travel as host/port strings and
 * ints; handles travel through the any/i64 ABI on the native path.
 */
#define VJ_SOCKET_BUILTIN_CONTRACTS(X)                                                                       \
    X("_socket_listen_tcp", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_local_port", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_accept_tcp", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_connect_tcp", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_read_tcp", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_write_tcp", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_shutdown_write", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_close", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_is_listener", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_is_connection", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_is_udp", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_bind_udp", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_send_to", VJ_BUILTIN_RET_INT, 4, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,               \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                  \
    X("_socket_recv_from", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_SOCKET_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_socket_builtin_contracts[] = {
    VJ_SOCKET_BUILTIN_CONTRACTS(VJ_SOCKET_BUILTIN_SPEC_ENTRY)
};

#undef VJ_SOCKET_BUILTIN_SPEC_ENTRY

static const size_t vj_socket_builtin_contract_count =
    sizeof(vj_socket_builtin_contracts) / sizeof(vj_socket_builtin_contracts[0]);

#endif
