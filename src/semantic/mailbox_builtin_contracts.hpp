#ifndef VJ_MAILBOX_BUILTIN_CONTRACTS_H
#define VJ_MAILBOX_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

/*
 * std.mailbox Phase A surface. CAF Phase B replaces the in-process queue.
 */
#define VJ_MAILBOX_BUILTIN_CONTRACTS(X)                                                                      \
    X("_mailbox_create", VJ_BUILTIN_RET_ANY, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_mailbox_send", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_mailbox_try_receive", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_mailbox_close", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_mailbox_is_mailbox", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_MAILBOX_BUILTIN_COUNT_ENTRY(...) +1
enum class MailboxBuiltinContractCount : size_t {
    value =
        0 VJ_MAILBOX_BUILTIN_CONTRACTS(VJ_MAILBOX_BUILTIN_COUNT_ENTRY)
};
#undef VJ_MAILBOX_BUILTIN_COUNT_ENTRY

inline constexpr size_t VJ_MAILBOX_BUILTIN_CONTRACT_COUNT =
    static_cast<size_t>(MailboxBuiltinContractCount::value);

#define VJ_MAILBOX_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2,  \
                                      p3, p4, p5)                                                            \
    {name, return_kind, param_count, 0, {s0, s1, s2, s3, s4, s5}, {p0, p1, p2, p3, p4, p5}},

static const VJBuiltinContractSpec
    vj_mailbox_builtin_contracts[VJ_MAILBOX_BUILTIN_CONTRACT_COUNT] = {
        VJ_MAILBOX_BUILTIN_CONTRACTS(VJ_MAILBOX_BUILTIN_SPEC_ENTRY)};

#undef VJ_MAILBOX_BUILTIN_SPEC_ENTRY

static const size_t vj_mailbox_builtin_contract_count = VJ_MAILBOX_BUILTIN_CONTRACT_COUNT;

#endif
