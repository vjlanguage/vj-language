#ifndef VJ_CPP_CRYPTO_PRIMITIVES_HPP
#define VJ_CPP_CRYPTO_PRIMITIVES_HPP

#include <array>
#include <optional>
#include <string>
#include <sodium.h>

namespace vj::engine::cpp {

// Temporary native secrets have one noncopyable owner and are wiped on every exit.
template <std::size_t Size> class CryptoSecretBuffer {
public:
    CryptoSecretBuffer() = default;
    CryptoSecretBuffer(const CryptoSecretBuffer&) = delete;
    CryptoSecretBuffer& operator=(const CryptoSecretBuffer&) = delete;
    ~CryptoSecretBuffer() { sodium_memzero(bytes.data(), bytes.size()); }
    std::array<unsigned char, Size> bytes{};
};

[[nodiscard]] inline std::optional<std::string> ed25519_keypair_hex(std::string& error) {
    error.clear();
    static const int initialized = sodium_init();
    if (initialized < 0) {
        error = "libsodium initialization failed";
        return std::nullopt;
    }
    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> public_key{};
    CryptoSecretBuffer<crypto_sign_SECRETKEYBYTES> secret_key;
    if (crypto_sign_keypair(public_key.data(), secret_key.bytes.data()) != 0) {
        error = "Ed25519 key generation failed";
        return std::nullopt;
    }
    // The public contract intentionally exports seed||public as hexadecimal.
    // Allocate the final output once; no additional textual secret copy exists.
    constexpr auto public_hex_size = crypto_sign_PUBLICKEYBYTES * 2;
    constexpr auto secret_hex_size = crypto_sign_SECRETKEYBYTES * 2;
    std::string output(public_hex_size + 1 + secret_hex_size, '\0');
    sodium_bin2hex(output.data(), public_hex_size + 1, public_key.data(), public_key.size());
    output[public_hex_size] = '|';
    sodium_bin2hex(output.data() + public_hex_size + 1, secret_hex_size + 1,
        secret_key.bytes.data(), secret_key.bytes.size());
    return output;
}

} // namespace vj::engine::cpp
#endif
