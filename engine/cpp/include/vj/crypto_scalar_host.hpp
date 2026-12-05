#pragma once
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/utf8_scalars.hpp"
#include "vj/crypto_sodium_init.hpp"
#include <sodium.h>
#include "vj/entity_sha1.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace vj::engine::cpp {
enum class CryptoHmacSha256Status : std::uint8_t {
    Success,
    InitializationFailed,
    OperationFailed,
};

namespace detail {

template <int (*EnsureInitialized)()>
inline CryptoHmacSha256Status crypto_hmac_sha256_using(
    std::span<const std::uint8_t> key,
    std::span<const std::uint8_t> message,
    std::array<std::uint8_t, crypto_auth_hmacsha256_BYTES>& tag) noexcept {
    tag.fill(0);
    if (EnsureInitialized() != 0) {
        return CryptoHmacSha256Status::InitializationFailed;
    }

    crypto_auth_hmacsha256_state state{};
    const bool initialized = crypto_auth_hmacsha256_init(&state, key.data(), key.size()) == 0;
    const bool updated = initialized &&
        crypto_auth_hmacsha256_update(&state, message.data(), message.size()) == 0;
    const bool finalized = updated && crypto_auth_hmacsha256_final(&state, tag.data()) == 0;
    sodium_memzero(&state, sizeof(state));
    if (!finalized) {
        sodium_memzero(tag.data(), tag.size());
        return CryptoHmacSha256Status::OperationFailed;
    }
    return CryptoHmacSha256Status::Success;
}

}  // namespace detail

inline CryptoHmacSha256Status crypto_hmac_sha256(
    std::span<const std::uint8_t> key,
    std::span<const std::uint8_t> message,
    std::array<std::uint8_t, crypto_auth_hmacsha256_BYTES>& tag) noexcept {
    return detail::crypto_hmac_sha256_using<&vj_sodium_init_once>(key, message, tag);
}

inline VjStatus call_crypto_scalar(ValueStore& values, VJCompilerHostIdentity operation,
    std::uint32_t result_type, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    using I=VJCompilerHostIdentity;
    if (operation == I::CryptoHmacSha256) {
        if (result_type != static_cast<std::uint32_t>(VJCompilerHostType::Bytes) || arguments.size() != 2) {
            error = "HMAC-SHA256 signature mismatch";
            return VJ_STATUS_FAILED;
        }
        const auto key = values.bytes_view(arguments[0], error);
        if (!key) return VJ_STATUS_FAILED;
        const auto message = values.bytes_view(arguments[1], error);
        if (!message) return VJ_STATUS_FAILED;
        std::array<std::uint8_t, crypto_auth_hmacsha256_BYTES> tag{};
        const auto status = crypto_hmac_sha256(*key, *message, tag);
        if (status != CryptoHmacSha256Status::Success) {
            error = status == CryptoHmacSha256Status::InitializationFailed
                ? "libsodium initialization failed"
                : "HMAC-SHA256 operation failed";
            return VJ_STATUS_FAILED;
        }
        const auto value = values.make_bytes(tag, error);
        sodium_memzero(tag.data(), tag.size());
        if (!value) return VJ_STATUS_FAILED;
        result = *value;
        return VJ_STATUS_OK;
    }
    const bool decode=operation==I::CryptoBase64UrlDecode;
    const auto expected=decode?VJCompilerHostType::NullableString:VJCompilerHostType::String;
    if ((operation!=I::CryptoSha1Base64 && operation!=I::CryptoSha1Base64Bytes && operation!=I::CryptoSha256Hex && operation!=I::CryptoRandomToken &&
         operation!=I::CryptoBase64UrlEncode && !decode) ||
        result_type!=static_cast<std::uint32_t>(expected) || arguments.size()!=1) {
        error="Crypto scalar signature mismatch";return VJ_STATUS_FAILED;
    }
    if(vj_sodium_init_once()!=0) {error="libsodium initialization failed";return VJ_STATUS_FAILED;}
    std::optional<VjValue> owned;
    if(operation==I::CryptoBase64UrlEncode || decode) {
        auto text=values.string_view(arguments[0],error);if(!text)return VJ_STATUS_FAILED;
        if(decode) {
            std::string decoded(text->size(),'\0');std::size_t length=0;const char* end=nullptr;
            const auto status=sodium_base642bin(reinterpret_cast<unsigned char*>(decoded.data()),decoded.size(),
                text->data(),text->size(),nullptr,&length,&end,sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            decoded.resize(length);
            if(status!=0 || end!=text->data()+text->size() || !valid_utf8(decoded)) {
                result={VJ_VALUE_NULL,0,0};return VJ_STATUS_OK;
            }
            owned=values.make_string(decoded,error);
        } else {
            // Check before libsodium's size arithmetic or allocating the output.
            if(text->size()>(std::string{}.max_size()-4)/4*3) {
                error="Base64url input exceeds output size limit";return VJ_STATUS_FAILED;
            }
            const auto length=sodium_base64_encoded_len(text->size(),sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            std::string encoded(length,'\0');
            sodium_bin2base64(encoded.data(),encoded.size(),reinterpret_cast<const unsigned char*>(text->data()),
                text->size(),sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            owned=values.make_string(std::string_view(encoded.data(),encoded.size()-1),error);
        }
    } else if (operation == I::CryptoSha1Base64 || operation == I::CryptoSha1Base64Bytes) {
        std::string_view message = "";
        if (operation == I::CryptoSha1Base64) {
            const auto text = values.string_view(arguments[0],error);
            if (!text) return VJ_STATUS_FAILED;
            message = *text;
        } else {
            const auto bytes = values.bytes_view(arguments[0],error);
            if (!bytes) return VJ_STATUS_FAILED;
            if (!bytes->empty()) message = {reinterpret_cast<const char*>(bytes->data()),bytes->size()};
        }
        const auto encoded = sha1Base64(message,error);
        if (!encoded) return VJ_STATUS_FAILED;
        owned = values.make_string(*encoded, error);
    } else if(operation==I::CryptoSha256Hex) {
        auto text=values.string_view(arguments[0],error);if(!text)return VJ_STATUS_FAILED;
        std::array<unsigned char,crypto_hash_sha256_BYTES> digest{};
        if(crypto_hash_sha256(digest.data(),reinterpret_cast<const unsigned char*>(text->data()),text->size())!=0) {
            error="SHA-256 provider failed";return VJ_STATUS_FAILED;
        }
        std::array<char,crypto_hash_sha256_BYTES*2+1> hex{};
        sodium_bin2hex(hex.data(),hex.size(),digest.data(),digest.size());
        owned=values.make_string(std::string_view(hex.data(),hex.size()-1),error);
    } else {
        if(arguments[0].tag!=VJ_VALUE_INT || arguments[0].auxiliary!=0) {
            error="Random token requires a canonical Int";return VJ_STATUS_FAILED;
        }
        const auto size=std::bit_cast<std::int64_t>(arguments[0].payload);
        if(size<0 || size>1024*1024) {
            error="Random token entropy must be between 0 and 1048576 bytes";return VJ_STATUS_FAILED;
        }
        std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
        struct Wipe {std::vector<unsigned char>& bytes;~Wipe(){if(!bytes.empty())sodium_memzero(bytes.data(),bytes.size());}} wipe{bytes};
        if(!bytes.empty())randombytes_buf(bytes.data(),bytes.size());
        const auto length=sodium_base64_encoded_len(bytes.size(),sodium_base64_VARIANT_URLSAFE_NO_PADDING);
        std::string encoded(length,'\0');
        sodium_bin2base64(encoded.data(),encoded.size(),bytes.data(),bytes.size(),sodium_base64_VARIANT_URLSAFE_NO_PADDING);
        owned=values.make_string(std::string_view(encoded.data(),encoded.size()-1),error);
    }
    if(!owned)return VJ_STATUS_FAILED;
    result=*owned;return VJ_STATUS_OK;
}
}
