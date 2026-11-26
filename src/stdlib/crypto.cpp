/**
 * @file crypto.cpp
 * @brief VJ Cryptography Library (C++20 migration)
 *
 * Routing layer over libsodium + mbedTLS backends (crypto_third_party.c, crypto_mbedtls.c).
 */

#include "vj/crypto.hpp"
#include "vj/crypto_impl.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <span>
#include <unistd.h>

#include "../utils/vj_alloc.hpp"

#include "sodium/crypto_auth_hmacsha256.h"
#include "sodium/crypto_auth_hmacsha512.h"
#include "sodium/crypto_hash_sha256.h"
#include "sodium/crypto_hash_sha512.h"
#include "sodium/crypto_kdf_hkdf_sha256.h"
#include "sodium/crypto_kdf_hkdf_sha512.h"
#include "sodium/crypto_pwhash.h"
#include "sodium/randombytes.h"
#include "sodium/utils.h"
#include "vj/crypto_sodium_init.hpp"
#include "crypto_third_party_internal.hpp"
#include "crypto_mbedtls_internal.hpp"

namespace vj::crypto {

static inline std::span<const std::uint8_t> byte_span(const std::uint8_t* data, std::size_t len) {
    return std::span<const std::uint8_t>(data, len);
}

static inline bool constant_time_equal(std::span<const std::uint8_t> a,
                                       std::span<const std::uint8_t> b) {
    if (a.size() != b.size()) {
        return false;
    }
    if (a.empty()) {
        return true;
    }
    return sodium_memcmp(a.data(), b.data(), a.size()) == 0;
}

}  // namespace vj::crypto

#define vj_hash_digest_size vj_hash_digest_size_impl
#define vj_hash_block_size vj_hash_block_size_impl
#define vj_hash vj_hash_impl
#define vj_hash_string vj_hash_string_impl
#define vj_hmac_init vj_hmac_init_impl
#define vj_hmac_update vj_hmac_update_impl
#define vj_hmac_final vj_hmac_final_impl
#define vj_hmac vj_hmac_impl
#define vj_crypto_random_create vj_crypto_random_create_impl
#define vj_crypto_random_free vj_crypto_random_free_impl
#define vj_crypto_random_bytes vj_crypto_random_bytes_impl
#define vj_random_bytes vj_random_bytes_impl
#define vj_random_uint32 vj_random_uint32_impl
#define vj_random_uint64 vj_random_uint64_impl
#define vj_random_range vj_random_range_impl
#define vj_base64_encode_len vj_base64_encode_len_impl
#define vj_base64_decode_len vj_base64_decode_len_impl
#define vj_base64_encode vj_base64_encode_impl
#define vj_base64_decode vj_base64_decode_impl
#define vj_base64_encode_alloc vj_base64_encode_alloc_impl
#define vj_base64_decode_alloc vj_base64_decode_alloc_impl
#define vj_base64url_decode_len vj_base64url_decode_len_impl
#define vj_base64url_decode vj_base64url_decode_impl
#define vj_base64url_encode_len vj_base64url_encode_len_impl
#define vj_base64url_encode vj_base64url_encode_impl
#define vj_hex_encode vj_hex_encode_impl
#define vj_hex_decode vj_hex_decode_impl
#define vj_hex_encode_alloc vj_hex_encode_alloc_impl
#define vj_hex_decode_alloc vj_hex_decode_alloc_impl
#define vj_pbkdf2 vj_pbkdf2_impl
#define vj_pbkdf2_hmac vj_pbkdf2_hmac_impl
#define vj_rsa_verify_rs256 vj_rsa_verify_rs256_impl
#define vj_rsa_verify_ps256 vj_rsa_verify_ps256_impl
#define vj_crypto_compare vj_crypto_compare_impl
#define vj_crypto_is_zero vj_crypto_is_zero_impl
#define vj_hkdf_extract vj_hkdf_extract_impl
#define vj_hkdf_expand vj_hkdf_expand_impl
#define vj_hkdf vj_hkdf_impl
#define vj_create_hmac_signature vj_create_hmac_signature_impl
#define vj_verify_hmac_signature vj_verify_hmac_signature_impl
#define vj_secure_zero vj_secure_zero_impl
#define vj_secure_alloc vj_secure_alloc_impl
#define vj_secure_free vj_secure_free_impl

struct VjCryptoRandom {
    int fd;
};

namespace vj::crypto {

// ============================================================================
// Generic Hash Functions
// ============================================================================

size_t vj_hash_digest_size(VjHashAlgorithm algo) {
    switch (algo) {
        case VJ_HASH_MD5:
            return VJ_MD5_DIGEST_SIZE;
        case VJ_HASH_SHA1:
            return VJ_SHA1_DIGEST_SIZE;
        case VJ_HASH_SHA256:
            return VJ_SHA256_DIGEST_SIZE;
        case VJ_HASH_SHA384:
            return VJ_SHA384_DIGEST_SIZE;
        case VJ_HASH_SHA512:
            return VJ_SHA512_DIGEST_SIZE;
        default:
            return 0;
    }
}

size_t vj_hash_block_size(VjHashAlgorithm algo) {
    switch (algo) {
        case VJ_HASH_MD5:
        case VJ_HASH_SHA1:
        case VJ_HASH_SHA256:
            return VJ_SHA256_BLOCK_SIZE;
        case VJ_HASH_SHA384:
        case VJ_HASH_SHA512:
            return VJ_SHA512_BLOCK_SIZE;
        default:
            return 0;
    }
}

bool vj_hash(VjHashAlgorithm algo, const uint8_t* data, size_t len, uint8_t* digest) {
    if (!digest) {
        return false;
    }

    /* Use libsodium for SHA-256 and SHA-512; fall through for MD5/SHA-1 */
    if (algo == VJ_HASH_SHA256) {
        return vj_sodium_init_once() == 0 &&
               crypto_hash_sha256(digest, data, (unsigned long long)len) == 0;
    }
    if (algo == VJ_HASH_SHA512) {
        return vj_sodium_init_once() == 0 &&
               crypto_hash_sha512(digest, data, (unsigned long long)len) == 0;
    }

    switch (algo) {
        case VJ_HASH_MD5:
            vj_md5(data, len, digest);
            return true;
        case VJ_HASH_SHA1:
            vj_sha1(data, len, digest);
            return true;
        case VJ_HASH_SHA256:
            vj_sha256(data, len, digest);
            return true;
        case VJ_HASH_SHA384:
            vj_sha384(data, len, digest);
            return true;
        case VJ_HASH_SHA512:
            vj_sha512(data, len, digest);
            return true;
        default:
            return false;
    }
}

bool vj_hash_string(VjHashAlgorithm algo, const char* str, uint8_t* digest) {
    if (!str) {
        return false;
    }
    return vj_hash(algo, (const uint8_t*)str, strlen(str), digest);
}

// ============================================================================
// HMAC Implementation
// ============================================================================

static void vj_hmac_discard_active(VjHMACContext* ctx) {
    if (!ctx || !ctx->active) {
        return;
    }

#ifdef VJ_USE_MBEDTLS
    if (ctx->backend == VJ_HMAC_BACKEND_MBEDTLS) {
        uint8_t discarded[VJ_SHA512_DIGEST_SIZE] = {};
        vj_mb_hmac_final(ctx, discarded);
        sodium_memzero(discarded, sizeof(discarded));
        return;
    }
#endif

    if (ctx->algo == VJ_HASH_SHA256) {
        sodium_memzero(&ctx->state.sha256, sizeof(ctx->state.sha256));
    } else if (ctx->algo == VJ_HASH_SHA512) {
        sodium_memzero(&ctx->state.sha512, sizeof(ctx->state.sha512));
    }
#ifndef VJ_USE_MBEDTLS
    sodium_memzero(ctx->key_pad, sizeof(ctx->key_pad));
    sodium_memzero(&ctx->hash_ctx, sizeof(ctx->hash_ctx));
#endif
    ctx->active = false;
}

void vj_hmac_init(VjHMACContext* ctx, VjHashAlgorithm algo, const uint8_t* key, size_t key_len) {
    if (!ctx) {
        return;
    }

    vj_hmac_discard_active(ctx);
    ctx->algo = algo;
    ctx->active = false;
    ctx->backend = VJ_HMAC_BACKEND_SODIUM;
    if (!key && key_len != 0) {
        return;
    }
    static const uint8_t empty_key = 0;
    if (!key) {
        key = &empty_key;
    }

#ifdef VJ_USE_MBEDTLS
    if (vj_mb_hmac_supported(algo)) {
        vj_mb_hmac_init(ctx, algo, key, key_len);
        return;
    }
    if (vj_sodium_init_once() != 0) {
        return;
    }
    if (algo == VJ_HASH_SHA256) {
        ctx->active = crypto_auth_hmacsha256_init(&ctx->state.sha256, key, key_len) == 0;
        return;
    }
    if (algo == VJ_HASH_SHA512) {
        ctx->active = crypto_auth_hmacsha512_init(&ctx->state.sha512, key, key_len) == 0;
    }
#else
    size_t block_size = vj_hash_block_size(algo);
    uint8_t key_block[128] = {0};
    if (block_size == 0) {
        return;
    }

#ifdef VJ_USE_LIBSODIUM
    if ((algo == VJ_HASH_SHA256 || algo == VJ_HASH_SHA384 || algo == VJ_HASH_SHA512) &&
        vj_sodium_init_once() != 0) {
        vj_secure_zero(key_block, sizeof(key_block));
        return;
    }
#endif

    if (key_len > block_size) {
        if (!vj_hash(algo, key, key_len, key_block)) {
            vj_secure_zero(key_block, sizeof(key_block));
            return;
        }
    } else {
        memcpy(key_block, key, key_len);
    }

    for (size_t i = 0; i < block_size; i++) {
        ctx->key_pad[i] = key_block[i] ^ 0x36;
    }

    switch (algo) {
        case VJ_HASH_MD5:
            vj_md5_init(&ctx->hash_ctx.md5);
            vj_md5_update(&ctx->hash_ctx.md5, ctx->key_pad, block_size);
            break;
        case VJ_HASH_SHA1:
            vj_sha1_init(&ctx->hash_ctx.sha1);
            vj_sha1_update(&ctx->hash_ctx.sha1, ctx->key_pad, block_size);
            break;
        case VJ_HASH_SHA256:
            vj_sha256_init(&ctx->hash_ctx.sha256);
            vj_sha256_update(&ctx->hash_ctx.sha256, ctx->key_pad, block_size);
            break;
        case VJ_HASH_SHA384:
        case VJ_HASH_SHA512:
            vj_sha512_init(&ctx->hash_ctx.sha512);
            vj_sha512_update(&ctx->hash_ctx.sha512, ctx->key_pad, block_size);
            break;
        default:
            break;
    }
    ctx->active = true;

    for (size_t i = 0; i < block_size; i++) {
        ctx->key_pad[i] = key_block[i] ^ 0x5c;
    }

    vj_secure_zero(key_block, sizeof(key_block));
#endif
}

void vj_hmac_update(VjHMACContext* ctx, const uint8_t* data, size_t len) {
    if (!ctx || len == 0) {
        return;
    }

    if (!ctx->active) {
        return;
    }
    if (!data) {
        vj_hmac_discard_active(ctx);
        return;
    }
#ifdef VJ_USE_MBEDTLS
    if (ctx->backend == VJ_HMAC_BACKEND_MBEDTLS) {
        vj_mb_hmac_update(ctx, data, len);
        return;
    }
    if (ctx->algo == VJ_HASH_SHA256) {
        if (crypto_auth_hmacsha256_update(&ctx->state.sha256, data,
                                          (unsigned long long)len) != 0) {
            sodium_memzero(&ctx->state.sha256, sizeof(ctx->state.sha256));
            ctx->active = false;
        }
    } else if (ctx->algo == VJ_HASH_SHA512) {
        if (crypto_auth_hmacsha512_update(&ctx->state.sha512, data,
                                          (unsigned long long)len) != 0) {
            sodium_memzero(&ctx->state.sha512, sizeof(ctx->state.sha512));
            ctx->active = false;
        }
    }
#else
    switch (ctx->algo) {
        case VJ_HASH_MD5:
            vj_md5_update(&ctx->hash_ctx.md5, data, len);
            break;
        case VJ_HASH_SHA1:
            vj_sha1_update(&ctx->hash_ctx.sha1, data, len);
            break;
        case VJ_HASH_SHA256:
            vj_sha256_update(&ctx->hash_ctx.sha256, data, len);
            break;
        case VJ_HASH_SHA384:
        case VJ_HASH_SHA512:
            vj_sha512_update(&ctx->hash_ctx.sha512, data, len);
            break;
        default:
            break;
    }
#endif
}

void vj_hmac_final(VjHMACContext* ctx, uint8_t* mac) {
    if (!ctx || !mac) {
        return;
    }

    if (!ctx->active) {
        const size_t digest_size = vj_hash_digest_size(ctx->algo);
        if (digest_size != 0) {
            memset(mac, 0, digest_size);
        }
        return;
    }
#ifdef VJ_USE_MBEDTLS
    if (ctx->backend == VJ_HMAC_BACKEND_MBEDTLS) {
        vj_mb_hmac_final(ctx, mac);
        return;
    }
    if (ctx->algo == VJ_HASH_SHA256) {
        int const status = crypto_auth_hmacsha256_final(&ctx->state.sha256, mac);
        sodium_memzero(&ctx->state.sha256, sizeof(ctx->state.sha256));
        if (status != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha256_BYTES);
        }
    } else if (ctx->algo == VJ_HASH_SHA512) {
        int const status = crypto_auth_hmacsha512_final(&ctx->state.sha512, mac);
        sodium_memzero(&ctx->state.sha512, sizeof(ctx->state.sha512));
        if (status != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha512_BYTES);
        }
    }
    ctx->active = false;
#else
    size_t digest_size = vj_hash_digest_size(ctx->algo);
    size_t block_size = vj_hash_block_size(ctx->algo);
    uint8_t inner_digest[64];

    switch (ctx->algo) {
        case VJ_HASH_MD5:
            vj_md5_final(&ctx->hash_ctx.md5, inner_digest);
            break;
        case VJ_HASH_SHA1:
            vj_sha1_final(&ctx->hash_ctx.sha1, inner_digest);
            break;
        case VJ_HASH_SHA256:
            vj_sha256_final(&ctx->hash_ctx.sha256, inner_digest);
            break;
        case VJ_HASH_SHA384:
            vj_sha384_final(&ctx->hash_ctx.sha512, inner_digest);
            break;
        case VJ_HASH_SHA512:
            vj_sha512_final(&ctx->hash_ctx.sha512, inner_digest);
            break;
        default:
            return;
    }

    switch (ctx->algo) {
        case VJ_HASH_MD5: {
            VjMD5Context outer;
            vj_md5_init(&outer);
            vj_md5_update(&outer, ctx->key_pad, block_size);
            vj_md5_update(&outer, inner_digest, digest_size);
            vj_md5_final(&outer, mac);
            break;
        }
        case VJ_HASH_SHA1: {
            VjSHA1Context outer;
            vj_sha1_init(&outer);
            vj_sha1_update(&outer, ctx->key_pad, block_size);
            vj_sha1_update(&outer, inner_digest, digest_size);
            vj_sha1_final(&outer, mac);
            break;
        }
        case VJ_HASH_SHA256: {
            VjSHA256Context outer;
            vj_sha256_init(&outer);
            vj_sha256_update(&outer, ctx->key_pad, block_size);
            vj_sha256_update(&outer, inner_digest, digest_size);
            vj_sha256_final(&outer, mac);
            break;
        }
        case VJ_HASH_SHA384: {
            VjSHA512Context outer;
            vj_sha384_init(&outer);
            vj_sha384_update(&outer, ctx->key_pad, block_size);
            vj_sha384_update(&outer, inner_digest, digest_size);
            vj_sha384_final(&outer, mac);
            break;
        }
        case VJ_HASH_SHA512: {
            VjSHA512Context outer;
            vj_sha512_init(&outer);
            vj_sha512_update(&outer, ctx->key_pad, block_size);
            vj_sha512_update(&outer, inner_digest, digest_size);
            vj_sha512_final(&outer, mac);
            break;
        }
        default:
            break;
    }

    vj_secure_zero(inner_digest, sizeof(inner_digest));
    vj_secure_zero(ctx->key_pad, sizeof(ctx->key_pad));
    vj_secure_zero(&ctx->hash_ctx, sizeof(ctx->hash_ctx));
    ctx->active = false;
#endif
}

bool vj_hmac(VjHashAlgorithm algo, const uint8_t* key, size_t key_len, const uint8_t* data,
             size_t data_len, uint8_t* mac) {
    if (!mac) {
        return false;
    }
    const size_t digest_size = vj_hash_digest_size(algo);
    if (digest_size != 0) {
        memset(mac, 0, digest_size);
    }
    if ((!key && key_len != 0) || (!data && data_len != 0)) {
        return false;
    }
    static const uint8_t empty_input = 0;
    if (!key) {
        key = &empty_input;
    }
    if (!data) {
        data = &empty_input;
    }

#ifdef VJ_USE_MBEDTLS
    if (vj_mb_hmac_supported(algo)) {
        const bool success = vj_mb_hmac(algo, key, key_len, data, data_len, mac);
        if (!success && digest_size != 0) {
            sodium_memzero(mac, digest_size);
        }
        return success;
    }
    if (algo == VJ_HASH_SHA256) {
        if (vj_sodium_init_once() != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha256_BYTES);
            return false;
        }
        crypto_auth_hmacsha256_state state{};
        int status = crypto_auth_hmacsha256_init(&state, key, key_len);
        if (status == 0) {
            status = crypto_auth_hmacsha256_update(&state, data,
                                                   (unsigned long long)data_len);
        }
        if (status == 0) {
            status = crypto_auth_hmacsha256_final(&state, mac);
        }
        sodium_memzero(&state, sizeof(state));
        if (status != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha256_BYTES);
            return false;
        }
        return true;
    }
    if (algo == VJ_HASH_SHA512) {
        if (vj_sodium_init_once() != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha512_BYTES);
            return false;
        }
        crypto_auth_hmacsha512_state state{};
        int status = crypto_auth_hmacsha512_init(&state, key, key_len);
        if (status == 0) {
            status = crypto_auth_hmacsha512_update(&state, data,
                                                   (unsigned long long)data_len);
        }
        if (status == 0) {
            status = crypto_auth_hmacsha512_final(&state, mac);
        }
        sodium_memzero(&state, sizeof(state));
        if (status != 0) {
            sodium_memzero(mac, crypto_auth_hmacsha512_BYTES);
            return false;
        }
        return true;
    }
    return false;
#else
    VjHMACContext ctx;
    vj_hmac_init(&ctx, algo, key, key_len);
    if (!ctx.active) {
        const size_t digest_size = vj_hash_digest_size(algo);
        if (digest_size != 0) {
            memset(mac, 0, digest_size);
        }
        return false;
    }
    vj_hmac_update(&ctx, data, data_len);
    if (!ctx.active) {
        if (digest_size != 0) {
            memset(mac, 0, digest_size);
        }
        return false;
    }
    vj_hmac_final(&ctx, mac);
    return true;
#endif
}

// ============================================================================

// ============================================================================
// Random Number Generation
// ============================================================================

VjCryptoRandom* vj_crypto_random_create(void) {
    VjCryptoRandom* rng = static_cast<VjCryptoRandom*>(vj_heap_alloc(sizeof(VjCryptoRandom)));
    if (!rng) {
        return nullptr;
    }

    rng->fd = open("/dev/urandom", O_RDONLY); // NOLINT(misc-include-cleaner): POSIX random-device API.
    if (rng->fd < 0) {
        vj_heap_free(rng);
        return nullptr;
    }

    return rng;
}

void vj_crypto_random_free(VjCryptoRandom* rng) {
    if (rng) {
        if (rng->fd >= 0) {
            close(rng->fd);
        }
        vj_heap_free(rng);
    }
}

bool vj_crypto_random_bytes(VjCryptoRandom* rng, uint8_t* buffer, size_t len) {
    if (!buffer) {
        return false;
    }
    (void)rng;
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    randombytes_buf(buffer, len);
    return true;
}

bool vj_random_bytes(uint8_t* buffer, size_t len) {
    if (!buffer) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    randombytes_buf(buffer, len);
    return true;
}

uint32_t vj_random_uint32(void) {
    uint32_t value = 0;
    vj_random_bytes((uint8_t*)&value, sizeof(value));
    return value;
}

uint64_t vj_random_uint64(void) {
    uint64_t value = 0;
    vj_random_bytes((uint8_t*)&value, sizeof(value));
    return value;
}

uint32_t vj_random_range(uint32_t max) {
    if (max == 0) {
        return 0;
    }
    if (vj_sodium_init_once() != 0) {
        return 0;
    }
    return randombytes_uniform(max);
}

// vj_random_uuid, vj_nanoid_generate, vj_uuid_v4_generate live in modern_uuid_bridge.cpp

// ============================================================================
// Base64 Encoding/Decoding
// ============================================================================

size_t vj_base64_encode_len(size_t input_len) {
    return vj_tp_base64_encode_len(input_len);
}

size_t vj_base64_decode_len(const char* input, size_t input_len) {
    return vj_tp_base64_decode_len(input, input_len);
}

char* vj_base64_encode(const uint8_t* data, size_t len, char* output, size_t output_size) {
    return vj_tp_base64_encode(data, len, output, output_size);
}

size_t vj_base64_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size) {
    return vj_tp_base64_decode(input, input_len, output, output_size);
}

char* vj_base64_encode_alloc(const uint8_t* data, size_t len) {
    return vj_tp_base64_encode_alloc(data, len);
}

uint8_t* vj_base64_decode_alloc(const char* input, size_t* output_len) {
    return vj_tp_base64_decode_alloc(input, output_len);
}

size_t vj_base64url_decode_len(const char* input, size_t input_len) {
    return vj_tp_base64url_decode_len(input, input_len);
}

size_t vj_base64url_decode(const char* input, size_t input_len, uint8_t* output,
                           size_t output_size) {
    return vj_tp_base64url_decode(input, input_len, output, output_size);
}

size_t vj_base64url_encode_len(size_t input_len) {
    return vj_tp_base64url_encode_len(input_len);
}

size_t vj_base64url_encode(const uint8_t* data, size_t len, char* output, size_t output_size) {
    return vj_tp_base64url_encode(data, len, output, output_size);
}

// ============================================================================
// Hex Encoding/Decoding
// ============================================================================

char* vj_hex_encode(const uint8_t* data, size_t len, char* output, size_t output_size) {
    return vj_tp_hex_encode(data, len, output, output_size);
}

size_t vj_hex_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size) {
    return vj_tp_hex_decode(input, input_len, output, output_size);
}

char* vj_hex_encode_alloc(const uint8_t* data, size_t len) {
    return vj_tp_hex_encode_alloc(data, len);
}

uint8_t* vj_hex_decode_alloc(const char* input, size_t* output_len) {
    return vj_tp_hex_decode_alloc(input, output_len);
}

// ============================================================================
// PBKDF2
// ============================================================================

bool vj_pbkdf2(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
               const uint8_t* salt, size_t salt_len, uint32_t iterations, uint8_t* key,
               size_t key_len) {
    if (!password || !key || iterations == 0) {
        return false;
    }

    (void)algo;
    unsigned long long opslimit = crypto_pwhash_OPSLIMIT_INTERACTIVE;
    size_t memlimit = crypto_pwhash_MEMLIMIT_INTERACTIVE;
    if (iterations >= 100000U) {
        opslimit = crypto_pwhash_OPSLIMIT_SENSITIVE;
        memlimit = crypto_pwhash_MEMLIMIT_SENSITIVE;
    } else if (iterations >= 10000U) {
        opslimit = crypto_pwhash_OPSLIMIT_MODERATE;
        memlimit = crypto_pwhash_MEMLIMIT_MODERATE;
    }
    return vj_pwhash_argon2id(password, password_len, salt, salt_len, opslimit, memlimit, key,
                              key_len);
}

bool vj_pbkdf2_hmac(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                    const uint8_t* salt, size_t salt_len, uint32_t iterations, uint8_t* key,
                    size_t key_len) {
    return vj_mb_pbkdf2_hmac(algo, password, password_len, salt, salt_len, iterations, key,
                             key_len);
}

#ifdef VJ_USE_MBEDTLS

bool vj_rsa_verify_rs256(const VjRSAPublicKey* key, const uint8_t* message, size_t message_len,
                         const uint8_t* signature, size_t signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(message, message_len, hash);
    return vj_rsa_verify_sha256_pkcs1(key, hash, signature, signature_len);
}

bool vj_rsa_verify_ps256(const VjRSAPublicKey* key, const uint8_t* message, size_t message_len,
                         const uint8_t* signature, size_t signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(message, message_len, hash);
    return vj_rsa_verify_sha256_pss(key, hash, signature, signature_len);
}

#endif /* VJ_USE_MBEDTLS */

// ============================================================================
// Constant-Time Comparison
// ============================================================================

bool vj_crypto_compare(const uint8_t* a, const uint8_t* b, size_t len) {
    if (!a || !b) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return vj::crypto::constant_time_equal(vj::crypto::byte_span(a, len),
                                           vj::crypto::byte_span(b, len));
}

bool vj_crypto_is_zero(const uint8_t* data, size_t len) {
    if (!data) {
        return false;
    }

    return vj_tp_crypto_is_zero(data, len);
}


// ============================================================================
// HKDF (RFC 5869)
// ============================================================================

bool vj_hkdf_extract(VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len, const uint8_t* ikm,
                     size_t ikm_len, uint8_t* prk) {
    if (!ikm || !prk) {
        return false;
    }

#ifdef VJ_USE_MBEDTLS
    if (vj_mb_hkdf_supported(algo)) {
        return vj_mb_hkdf_extract(algo, salt, salt_len, ikm, ikm_len, prk);
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    if (algo == VJ_HASH_SHA256) {
        return crypto_kdf_hkdf_sha256_extract(prk, salt, salt_len, ikm, ikm_len) == 0;
    }
    if (algo == VJ_HASH_SHA512) {
        return crypto_kdf_hkdf_sha512_extract(prk, salt, salt_len, ikm, ikm_len) == 0;
    }
    return false;
#else
    size_t hash_len = vj_hash_digest_size(algo);
    if (hash_len == 0)
        return false;

    uint8_t zero_salt[VJ_SHA512_DIGEST_SIZE] = {0};
    if (!salt || salt_len == 0) {
        salt = zero_salt;
        salt_len = hash_len;
    }

    return vj_hmac(algo, salt, salt_len, ikm, ikm_len, prk);
#endif
}

bool vj_hkdf_expand(VjHashAlgorithm algo, const uint8_t* prk, size_t prk_len, const uint8_t* info,
                    size_t info_len, uint8_t* okm, size_t okm_len) {
    if (!prk || !okm) {
        return false;
    }

#ifdef VJ_USE_MBEDTLS
    if (vj_mb_hkdf_supported(algo)) {
        return vj_mb_hkdf_expand(algo, prk, prk_len, info, info_len, okm, okm_len);
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    if (algo == VJ_HASH_SHA256 && prk_len == crypto_kdf_hkdf_sha256_KEYBYTES) {
        return crypto_kdf_hkdf_sha256_expand(okm, okm_len, (const char*)info, info_len, prk) == 0;
    }
    if (algo == VJ_HASH_SHA512 && prk_len == crypto_kdf_hkdf_sha512_KEYBYTES) {
        return crypto_kdf_hkdf_sha512_expand(okm, okm_len, (const char*)info, info_len, prk) == 0;
    }
    return false;
#else
    size_t hash_len = vj_hash_digest_size(algo);
    if (hash_len == 0)
        return false;

    // N = ceil(L/HashLen)
    size_t n = (okm_len + hash_len - 1) / hash_len;
    if (n > 255)
        return false;  // RFC limit

    uint8_t t[VJ_SHA512_DIGEST_SIZE] = {0};
    size_t t_len = 0;
    size_t offset = 0;

    for (size_t i = 1; i <= n; i++) {
        VjHMACContext ctx;
        vj_hmac_init(&ctx, algo, prk, prk_len);

        // T(i) = HMAC-Hash(PRK, T(i-1) | info | i)
        if (t_len > 0) {
            vj_hmac_update(&ctx, t, t_len);
        }
        if (info && info_len > 0) {
            vj_hmac_update(&ctx, info, info_len);
        }
        uint8_t counter = (uint8_t)i;
        vj_hmac_update(&ctx, &counter, 1);

        vj_hmac_final(&ctx, t);
        t_len = hash_len;

        // Copy to output
        size_t copy_len = (okm_len - offset < hash_len) ? (okm_len - offset) : hash_len;
        memcpy(okm + offset, t, copy_len);
        offset += copy_len;
    }

    vj_secure_zero(t, sizeof(t));
    return true;
#endif
}

bool vj_hkdf(VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len, const uint8_t* ikm, // NOLINT(readability-function-size): stable public crypto ABI.
             size_t ikm_len, const uint8_t* info, size_t info_len, uint8_t* okm, size_t okm_len) {
    size_t const hash_len = vj_hash_digest_size(algo);
    if (hash_len == 0) {
        return false;
    }

    uint8_t prk[VJ_SHA512_DIGEST_SIZE];

    if (!vj_hkdf_extract(algo, salt, salt_len, ikm, ikm_len, prk)) {
        return false;
    }

    bool const result = vj_hkdf_expand(algo, prk, hash_len, info, info_len, okm, okm_len);

    vj_secure_zero(prk, sizeof(prk));
    return result;
}

// ============================================================================
// Signature Verification
// ============================================================================

bool vj_create_hmac_signature(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                              const uint8_t* message, size_t message_len, uint8_t* signature,
                              size_t signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    size_t const hash_len = vj_hash_digest_size(algo);
    if (hash_len == 0 || signature_len < hash_len) {
        return false;
    }

    return vj_hmac(algo, key, key_len, message, message_len, signature);
}

bool vj_verify_hmac_signature(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                              const uint8_t* message, size_t message_len, const uint8_t* signature,
                              size_t signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    size_t const hash_len = vj_hash_digest_size(algo);
    if (hash_len == 0 || signature_len != hash_len) {
        return false;
    }

    uint8_t computed[VJ_SHA512_DIGEST_SIZE];

    if (!vj_hmac(algo, key, key_len, message, message_len, computed)) {
        vj_secure_zero(computed, sizeof(computed));
        return false;
    }

    // Constant-time comparison to prevent timing attacks
    bool const valid = vj_crypto_compare(signature, computed, hash_len);

    vj_secure_zero(computed, sizeof(computed));
    return valid;
}

// ============================================================================
// Secure Memory Operations
// ============================================================================

void vj_secure_zero(void* ptr, size_t len) {
    if (!ptr) {
        return;
    }

    sodium_memzero(ptr, len);
}

void* vj_secure_alloc(size_t size) {
    void* ptr = vj_heap_alloc(size);
    if (ptr) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void vj_secure_free(void* ptr, size_t size) {
    if (ptr) {
        vj_secure_zero(ptr, size);
        vj_heap_free(ptr);
    }
}

} // namespace vj::crypto

#undef vj_hash_digest_size
#undef vj_hash_block_size
#undef vj_hash
#undef vj_hash_string
#undef vj_hmac_init
#undef vj_hmac_update
#undef vj_hmac_final
#undef vj_hmac
#undef vj_crypto_random_create
#undef vj_crypto_random_free
#undef vj_crypto_random_bytes
#undef vj_random_bytes
#undef vj_random_uint32
#undef vj_random_uint64
#undef vj_random_range
#undef vj_base64_encode_len
#undef vj_base64_decode_len
#undef vj_base64_encode
#undef vj_base64_decode
#undef vj_base64_encode_alloc
#undef vj_base64_decode_alloc
#undef vj_base64url_decode_len
#undef vj_base64url_decode
#undef vj_base64url_encode_len
#undef vj_base64url_encode
#undef vj_hex_encode
#undef vj_hex_decode
#undef vj_hex_encode_alloc
#undef vj_hex_decode_alloc
#undef vj_pbkdf2
#undef vj_pbkdf2_hmac
#undef vj_rsa_verify_rs256
#undef vj_rsa_verify_ps256
#undef vj_crypto_compare
#undef vj_crypto_is_zero
#undef vj_hkdf_extract
#undef vj_hkdf_expand
#undef vj_hkdf
#undef vj_create_hmac_signature
#undef vj_verify_hmac_signature
#undef vj_secure_zero
#undef vj_secure_alloc
#undef vj_secure_free
