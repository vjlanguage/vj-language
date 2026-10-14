#ifndef VJ_DISPATCH_BUILTIN_CONTRACTS_H
#define VJ_DISPATCH_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

#define VJ_DISPATCH_BUILTIN_CONTRACTS(X)                                                                    \
    X("_call_handler", VJ_BUILTIN_RET_BOOL, 1, true, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn", VJ_BUILTIN_RET_BOOL, 1, true, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn2", VJ_BUILTIN_RET_BOOL, 3, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,           \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn2_direct", VJ_BUILTIN_RET_BOOL, 3, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,   \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn2_value", VJ_BUILTIN_RET_ANY, 3, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,       \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn3", VJ_BUILTIN_RET_BOOL, 4, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,           \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn3_direct", VJ_BUILTIN_RET_BOOL, 4, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,   \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_fn4", VJ_BUILTIN_RET_BOOL, 5, false, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,           \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_call_value", VJ_BUILTIN_RET_ANY, 1, true, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_handler_exists", VJ_BUILTIN_RET_BOOL, 1, false, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_has", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_kind", VJ_BUILTIN_RET_STRING, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,\
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_code", VJ_BUILTIN_RET_INT, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_code_name", VJ_BUILTIN_RET_STRING, 0, false, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                          \
    X("_dispatch_error_message", VJ_BUILTIN_RET_STRING, 0, false, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                          \
    X("_dispatch_error_file", VJ_BUILTIN_RET_STRING, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,\
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_line", VJ_BUILTIN_RET_INT, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_dispatch_error_clear", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_request_scope_begin", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_request_scope_end", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                             \
    X("_request_handler_scope_begin", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_request_handler_scope_end", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                             \
    X("_middleware_continuation_begin", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_next", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                             \
    X("_middleware_continuation_was_called", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_continuation_end", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_error_continuation_begin", VJ_BUILTIN_RET_BOOL, 2, false, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_error_continuation_server_id", VJ_BUILTIN_RET_INT, 0, false, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_error_continuation_conn_id", VJ_BUILTIN_RET_INT, 0, false, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                         \
    X("_middleware_error_continuation_end", VJ_BUILTIN_RET_BOOL, 0, false, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_DISPATCH_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, is_variadic, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, is_variadic, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_dispatch_builtin_contracts[] = {
    VJ_DISPATCH_BUILTIN_CONTRACTS(VJ_DISPATCH_BUILTIN_SPEC_ENTRY)
};

#undef VJ_DISPATCH_BUILTIN_SPEC_ENTRY

static const size_t vj_dispatch_builtin_contract_count =
    sizeof(vj_dispatch_builtin_contracts) / sizeof(vj_dispatch_builtin_contracts[0]);

#endif
