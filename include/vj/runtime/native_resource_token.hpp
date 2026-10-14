#pragma once

#include <cstdint>

namespace vj::runtime {

// Native compiled code transports opaque resources through the stable i64 ABI.
// The token carries its domain and kind so a plain integer or another resource
// domain cannot be accepted at an owner boundary.
enum class VjNativeResourceDomain : uint8_t {
    Filesystem = 1,
    Database = 2,
    Socket = 3,
    Task = 4,
};

constexpr uint64_t VJ_NATIVE_RESOURCE_TOKEN_MAGIC = 0x5000000000000000ULL;
constexpr uint64_t VJ_NATIVE_RESOURCE_TOKEN_MAGIC_MASK = 0xF000000000000000ULL;
constexpr uint64_t VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK = 0x0000FFFFFFFFFFFFULL;

constexpr int64_t vj_native_resource_make_token(VjNativeResourceDomain domain,
                                                 uint8_t kind,
                                                 uint64_t sequence) noexcept {
    uint64_t const bounded_sequence = sequence & VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
    if (bounded_sequence == 0 || kind == 0) return 0;
    uint64_t const token = VJ_NATIVE_RESOURCE_TOKEN_MAGIC |
                           (static_cast<uint64_t>(domain) << 48) |
                           (static_cast<uint64_t>(kind) << 40) |
                           bounded_sequence;
    return static_cast<int64_t>(token);
}

constexpr bool vj_native_resource_token_matches(int64_t token,
                                                VjNativeResourceDomain domain,
                                                uint8_t kind = 0) noexcept {
    uint64_t const raw = static_cast<uint64_t>(token);
    if (token <= 0 || (raw & VJ_NATIVE_RESOURCE_TOKEN_MAGIC_MASK) !=
                         VJ_NATIVE_RESOURCE_TOKEN_MAGIC ||
        ((raw >> 48) & 0xFFU) != static_cast<uint8_t>(domain) ||
        (raw & VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK) == 0) {
        return false;
    }
    return kind == 0 || ((raw >> 40) & 0xFFU) == kind;
}

constexpr uint8_t vj_native_resource_token_kind(int64_t token) noexcept {
    return static_cast<uint8_t>((static_cast<uint64_t>(token) >> 40) & 0xFFU);
}

}  // namespace vj::runtime
