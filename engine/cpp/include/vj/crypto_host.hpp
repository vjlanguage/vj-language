#ifndef VJ_CPP_CRYPTO_HOST_HPP
#define VJ_CPP_CRYPTO_HOST_HPP

#include "vj/crypto_primitives.hpp"
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include <span>
#include <string_view>
#include <algorithm>

namespace vj::engine::cpp {
class Ed25519KeyResource final : public NativeResource {
public:
    explicit Ed25519KeyResource(bool signing) : signing_(signing) {}
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(signing_ ? VJCompilerHostType::CryptoSigningKey :
            VJCompilerHostType::CryptoVerificationKey);
    }
    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> public_key{};
    CryptoSecretBuffer<crypto_sign_SECRETKEYBYTES> secret_key;
private:
    bool signing_;
};

inline bool decode_key_hex(std::string_view text, std::span<unsigned char> output) {
    if (text.size() != output.size() * 2) return false;
    std::size_t written = 0;
    const char* end = nullptr;
    return sodium_hex2bin(output.data(), output.size(), text.data(), text.size(),
        nullptr, &written, &end) == 0 && written == output.size() && end == text.data() + text.size();
}

inline VjStatus call_ed25519_host(ValueStore& values, VJCompilerHostIdentity operation,
    std::uint32_t result_type, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    static const int initialized = sodium_init();
    if (initialized < 0) { error = "libsodium initialization failed"; return VJ_STATUS_FAILED; }
    using I = VJCompilerHostIdentity;
    using T = VJCompilerHostType;
    const bool load_signing = operation == I::CryptoLoadSigningKey;
    const bool load_verification = operation == I::CryptoLoadVerificationKey;
    if (load_signing || load_verification) {
        if (arguments.size() != (load_signing ? 2U : 1U)) {
            error = "C++ key loader argument mismatch"; return VJ_STATUS_FAILED;
        }
        auto key = std::make_shared<Ed25519KeyResource>(load_signing);
        auto public_hex = values.string_view(arguments[load_signing ? 1 : 0], error);
        if (!public_hex) return VJ_STATUS_FAILED;
        if (!decode_key_hex(*public_hex, key->public_key)) {
            error = "Invalid Ed25519 public key hex"; return VJ_STATUS_FAILED;
        }
        if (load_signing) {
            auto seed_hex = values.string_view(arguments[0], error);
            if (!seed_hex) return VJ_STATUS_FAILED;
            std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> derived{};
            if (seed_hex->size() == crypto_sign_SEEDBYTES * 2) {
                CryptoSecretBuffer<crypto_sign_SEEDBYTES> seed;
                if (!decode_key_hex(*seed_hex, seed.bytes) ||
                    crypto_sign_seed_keypair(derived.data(), key->secret_key.bytes.data(), seed.bytes.data()) != 0) {
                    error = "Invalid Ed25519 seed or public key mismatch"; return VJ_STATUS_FAILED;
                }
            } else if (seed_hex->size() == crypto_sign_SECRETKEYBYTES * 2) {
                std::size_t written = 0; const char* end = nullptr;
                if (sodium_hex2bin(key->secret_key.bytes.data(), key->secret_key.bytes.size(), seed_hex->data(), seed_hex->size(), nullptr, &written, &end) != 0 ||
                    written != key->secret_key.bytes.size() || end != seed_hex->data() + seed_hex->size()) {
                    error = "Invalid Ed25519 secret key hex"; return VJ_STATUS_FAILED;
                }
                std::copy_n(key->secret_key.bytes.data() + crypto_sign_SEEDBYTES,
                    crypto_sign_PUBLICKEYBYTES, derived.data());
            } else {
                error = "Invalid Ed25519 seed or public key mismatch"; return VJ_STATUS_FAILED;
            }
            if (sodium_memcmp(derived.data(), key->public_key.data(), derived.size()) != 0) {
                error = "Invalid Ed25519 seed or public key mismatch"; return VJ_STATUS_FAILED;
            }
        }
        const std::array fields{VjValue{VJ_VALUE_INT, 0, 0}};
        auto carrier = values.make_native_record(result_type, fields, std::move(key), error);
        if (!carrier) return VJ_STATUS_FAILED;
        result = *carrier; return VJ_STATUS_OK;
    }
    const bool signing = operation == I::CryptoSignEd25519;
    if ((!signing && operation != I::CryptoVerifyEd25519) ||
        arguments.size() != (signing ? 2U : 3U) ||
        result_type != static_cast<std::uint32_t>(signing ? T::String : T::Bool)) {
        error = "C++ Ed25519 operation signature mismatch"; return VJ_STATUS_FAILED;
    }
    auto resource = values.native_resource(arguments[0], static_cast<std::uint32_t>(
        signing ? T::CryptoSigningKey : T::CryptoVerificationKey), error);
    if (!resource) return VJ_STATUS_FAILED;
    const auto key_owner = std::dynamic_pointer_cast<Ed25519KeyResource>(resource);
    if (!key_owner) {
        error = "C++ Ed25519 native resource type mismatch"; return VJ_STATUS_FAILED;
    }
    const auto& key = *key_owner;
    auto message = values.string_view(arguments[1], error);
    if (!message) return VJ_STATUS_FAILED;
    std::array<unsigned char, crypto_sign_BYTES> signature{};
    if (signing) {
        if (crypto_sign_detached(signature.data(), nullptr,
            reinterpret_cast<const unsigned char*>(message->data()), message->size(),
            key.secret_key.bytes.data()) != 0) {
            error = "Ed25519 signing failed"; return VJ_STATUS_FAILED;
        }
        std::array<char, 87> encoded{};
        sodium_bin2base64(encoded.data(), encoded.size(), signature.data(), signature.size(),
            sodium_base64_VARIANT_URLSAFE_NO_PADDING);
        auto text = values.make_string(std::string_view(encoded.data(), 86), error);
        if (!text) return VJ_STATUS_FAILED;
        result = *text; return VJ_STATUS_OK;
    }
    auto encoded = values.string_view(arguments[2], error);
    if (!encoded) return VJ_STATUS_FAILED;
    std::size_t written = 0;
    const char* end = nullptr;
    bool valid = encoded->size() == 86 && sodium_base642bin(signature.data(), signature.size(),
        encoded->data(), encoded->size(), nullptr, &written, &end,
        sodium_base64_VARIANT_URLSAFE_NO_PADDING) == 0 && written == signature.size() &&
        end == encoded->data() + encoded->size();
    if (valid) {
        std::array<char, 87> canonical{};
        sodium_bin2base64(canonical.data(), canonical.size(), signature.data(), signature.size(),
            sodium_base64_VARIANT_URLSAFE_NO_PADDING);
        valid = *encoded == std::string_view(canonical.data(), 86) &&
            crypto_sign_verify_detached(signature.data(),
                reinterpret_cast<const unsigned char*>(message->data()), message->size(),
                key.public_key.data()) == 0;
    }
    result = {VJ_VALUE_BOOL, 0, valid ? 1U : 0U};
    return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif
