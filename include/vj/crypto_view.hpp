#pragma once

/**
 * @file crypto_view.hpp
 * @brief C++20 enum mappings and ownership contracts for the crypto ABI.
 */

#include "vj/crypto.hpp"

#include <type_traits>
#include <utility>

namespace vj {

enum class HashAlgorithm : int {
    md5 = VJ_HASH_MD5,
    sha1 = VJ_HASH_SHA1,
    sha256 = VJ_HASH_SHA256,
    sha384 = VJ_HASH_SHA384,
    sha512 = VJ_HASH_SHA512,
};

enum class AesKeySize : int {
    bits128 = VJ_AES_128,
    bits192 = VJ_AES_192,
    bits256 = VJ_AES_256,
};

enum class AesMode : int {
    ecb = VJ_AES_MODE_ECB,
    cbc = VJ_AES_MODE_CBC,
    ctr = VJ_AES_MODE_CTR,
    gcm = VJ_AES_MODE_GCM,
};

#if defined(VJ_USE_LIBSODIUM) || defined(VJ_USE_MBEDTLS)
enum class JwtValidationStatus : int {
    Ok = VJ_JWT_OK,
    FormatError = VJ_JWT_ERR_FORMAT,
    AlgorithmError = VJ_JWT_ERR_ALG,
    SignatureError = VJ_JWT_ERR_SIGNATURE,
    Expired = VJ_JWT_ERR_EXPIRED,
    NotYetValid = VJ_JWT_ERR_NOT_YET_VALID,
    IssuerError = VJ_JWT_ERR_ISSUER,
    AudienceError = VJ_JWT_ERR_AUDIENCE,
    PayloadError = VJ_JWT_ERR_PAYLOAD,
};
#endif

class CryptoRandomView {
   public:
    explicit CryptoRandomView(const VjCryptoRandom* random) noexcept : random_(random) {}
    [[nodiscard]] explicit operator bool() const noexcept { return random_ != nullptr; }
    [[nodiscard]] const VjCryptoRandom* get() const noexcept { return random_; }

   private:
    const VjCryptoRandom* random_;
};

class CryptoRandomGuard {
   public:
    CryptoRandomGuard() noexcept : random_(vj_crypto_random_create()) {}
    ~CryptoRandomGuard() noexcept { reset(); }

    CryptoRandomGuard(const CryptoRandomGuard&) = delete;
    CryptoRandomGuard& operator=(const CryptoRandomGuard&) = delete;
    CryptoRandomGuard(CryptoRandomGuard&& other) noexcept : random_(other.release()) {}

    CryptoRandomGuard& operator=(CryptoRandomGuard&& other) noexcept {
        if (this != &other) {
            reset();
            random_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return random_ != nullptr; }
    [[nodiscard]] VjCryptoRandom* get() const noexcept { return random_; }
    [[nodiscard]] CryptoRandomView view() const noexcept { return CryptoRandomView(random_); }
    [[nodiscard]] VjCryptoRandom* release() noexcept { return std::exchange(random_, nullptr); }

    void reset(VjCryptoRandom* random = nullptr) noexcept {
        if (random_ != nullptr) {
            vj_crypto_random_free(random_);
        }
        random_ = random;
    }

   private:
    VjCryptoRandom* random_;
};

static_assert(!std::is_copy_constructible_v<CryptoRandomGuard>);
static_assert(std::is_move_constructible_v<CryptoRandomGuard>);
static_assert(std::is_trivially_copyable_v<CryptoRandomView>);

}  // namespace vj
