#ifndef VJ_CPP_CRYPTO_UUID_HPP
#define VJ_CPP_CRYPTO_UUID_HPP
#include "vj/value_store.hpp"
#include "vj/compiler_host_identity.hpp"
#include "vj/compiler_host_contract.hpp"
#include <array>
#include <sodium.h>

namespace vj::engine::cpp {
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
    randombytes_buf(bytes.data(), bytes.size());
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
