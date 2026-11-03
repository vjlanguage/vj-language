#ifndef VJ_CPP_CRYPTO_UUID_HPP
#define VJ_CPP_CRYPTO_UUID_HPP
#include "vj/value_store.hpp"
#include "vj/compiler_host_identity.hpp"
#include "vj/compiler_host_contract.hpp"
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sodium.h>
#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace vj::engine::cpp {
inline std::uint64_t crypto_uuid_current_process_id() noexcept {
#if defined(_WIN32)
    return static_cast<std::uint64_t>(_getpid());
#else
    return static_cast<std::uint64_t>(::getpid());
#endif
}

// Match mature UUID implementations by batching OS-backed CSPRNG entropy.
// Thread-local ownership avoids a shared lock, and the process check drops
// inherited bytes after fork before a child can consume them.
inline void crypto_uuid_random_block(std::array<unsigned char,16>& output) noexcept {
    static constexpr std::size_t uuid_bytes = 16;
    static constexpr std::size_t cached_uuids = 128;
    struct Cache final {
        std::uint64_t process_id = 0;
        std::size_t next = uuid_bytes * cached_uuids;
        std::array<unsigned char,uuid_bytes * cached_uuids> entropy{};
        ~Cache() { sodium_memzero(entropy.data(), entropy.size()); }
    };
    thread_local Cache cache;

    const auto process_id = crypto_uuid_current_process_id();
    if (cache.process_id != process_id ||
        cache.next > cache.entropy.size() - uuid_bytes) {
        randombytes_buf(cache.entropy.data(), cache.entropy.size());
        cache.process_id = process_id;
        cache.next = 0;
    }
    std::memcpy(output.data(), cache.entropy.data() + cache.next, uuid_bytes);
    sodium_memzero(cache.entropy.data() + cache.next, uuid_bytes);
    cache.next += uuid_bytes;
}

inline VjStatus call_crypto_uuid(ValueStore& values, VJCompilerHostIdentity operation,
    std::uint32_t result_type, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    if (operation != VJCompilerHostIdentity::CryptoUuid || !arguments.empty() ||
        result_type != static_cast<std::uint32_t>(VJCompilerHostType::String)) {
        error = "C++ UUID operation signature mismatch";
        return VJ_STATUS_FAILED;
    }
    static const int initialized = sodium_init();
    if (initialized < 0) {
        error = "libsodium initialization failed";
        return VJ_STATUS_FAILED;
    }
    std::array<unsigned char,16> bytes{};
    crypto_uuid_random_block(bytes);
    bytes[6] = static_cast<unsigned char>((bytes[6] & 0x0f) | 0x40);
    bytes[8] = static_cast<unsigned char>((bytes[8] & 0x3f) | 0x80);
    constexpr char hex[] = "0123456789abcdef";
    std::array<char,36> text{};
    std::size_t output = 0;
    for (std::size_t i=0;i<bytes.size();++i) {
        if (i==4 || i==6 || i==8 || i==10) text[output++]='-';
        text[output++]=hex[bytes[i]>>4];
        text[output++]=hex[bytes[i]&0x0f];
    }
    auto owned=values.make_string(std::string_view(text.data(),text.size()),error);
    if (!owned) return VJ_STATUS_FAILED;
    result=*owned;
    return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif
