/**
 * @file crypto_third_party.cpp
 * @brief Third-party digest backends when VJ_USE_LIBSODIUM is enabled.
 *
 * - MD5 / SHA-1: mbedTLS (when VJ_USE_MBEDTLS)
 * - SHA-256 / SHA-512 / SHA-384: libsodium crypto_hash_*
 * - AES-256-GCM: libsodium crypto_aead_aes256gcm
 * - Argon2id password hashing: libsodium crypto_pwhash
 * - XChaCha20-Poly1305 AEAD: libsodium crypto_aead_xchacha20poly1305_ietf
 * - Ed25519 signatures: libsodium crypto_sign_ed25519
 */

#include "../utils/vj_alloc.hpp"

#include "vj/crypto.hpp"


#ifdef VJ_USE_LIBSODIUM

#include "vj/crypto_sodium_init.hpp"
#include "crypto_third_party_internal.hpp"
#include "vj/crypto_third_party_impl.hpp"
#include <cstdint>
#include <cstring>

#include "crypto_mbedtls_internal.hpp"
#include "sodium/crypto_aead_aes256gcm.h"
#include "sodium/crypto_aead_xchacha20poly1305.h"
#include "sodium/crypto_hash_sha256.h"
#include "sodium/crypto_hash_sha512.h"
#include "sodium/crypto_pwhash.h"
#include "sodium/crypto_sign_ed25519.h"
#include "sodium/utils.h"

#define vj_md5_init vj_md5_init_impl
#define vj_md5_update vj_md5_update_impl
#define vj_md5_final vj_md5_final_impl
#define vj_md5 vj_md5_impl
#define vj_sha1_init vj_sha1_init_impl
#define vj_sha1_update vj_sha1_update_impl
#define vj_sha1_final vj_sha1_final_impl
#define vj_sha1 vj_sha1_impl
#define vj_sha256_init vj_sha256_init_impl
#define vj_sha256_update vj_sha256_update_impl
#define vj_sha256_final vj_sha256_final_impl
#define vj_sha256 vj_sha256_impl
#define vj_sha512_init vj_sha512_init_impl
#define vj_sha512_update vj_sha512_update_impl
#define vj_sha512_final vj_sha512_final_impl
#define vj_sha512 vj_sha512_impl
#define vj_sha384_init vj_sha384_init_impl
#define vj_sha384_update vj_sha384_update_impl
#define vj_sha384_final vj_sha384_final_impl
#define vj_sha384 vj_sha384_impl
#define vj_aead_aes256gcm_encrypt vj_aead_aes256gcm_encrypt_impl
#define vj_aead_aes256gcm_decrypt vj_aead_aes256gcm_decrypt_impl
#define vj_aes_init_encrypt vj_aes_init_encrypt_impl
#define vj_aes_init_decrypt vj_aes_init_decrypt_impl
#define vj_aes_encrypt vj_aes_encrypt_impl
#define vj_aes_decrypt vj_aes_decrypt_impl
#define vj_aes_encrypt_padded vj_aes_encrypt_padded_impl
#define vj_aes_decrypt_padded vj_aes_decrypt_padded_impl
#define vj_tp_base64_encode_len vj_tp_base64_encode_len_impl
#define vj_tp_base64_decode_len vj_tp_base64_decode_len_impl
#define vj_tp_base64_encode vj_tp_base64_encode_impl
#define vj_tp_base64_decode vj_tp_base64_decode_impl
#define vj_tp_base64_encode_alloc vj_tp_base64_encode_alloc_impl
#define vj_tp_base64_decode_alloc vj_tp_base64_decode_alloc_impl
#define vj_tp_base64url_decode_len vj_tp_base64url_decode_len_impl
#define vj_tp_base64url_decode vj_tp_base64url_decode_impl
#define vj_tp_base64url_encode_len vj_tp_base64url_encode_len_impl
#define vj_tp_base64url_encode vj_tp_base64url_encode_impl
#define vj_tp_hex_encode vj_tp_hex_encode_impl
#define vj_tp_hex_decode vj_tp_hex_decode_impl
#define vj_tp_hex_encode_alloc vj_tp_hex_encode_alloc_impl
#define vj_tp_hex_decode_alloc vj_tp_hex_decode_alloc_impl
#define vj_tp_crypto_is_zero vj_tp_crypto_is_zero_impl
#define vj_pwhash_argon2id vj_pwhash_argon2id_impl
#define vj_pwhash_argon2id_interactive vj_pwhash_argon2id_interactive_impl
#define vj_pwhash_argon2id_moderate vj_pwhash_argon2id_moderate_impl
#define vj_pwhash_argon2id_sensitive vj_pwhash_argon2id_sensitive_impl
#define vj_aead_xchacha20poly1305_encrypt vj_aead_xchacha20poly1305_encrypt_impl
#define vj_aead_xchacha20poly1305_decrypt vj_aead_xchacha20poly1305_decrypt_impl
#define vj_ed25519_keypair vj_ed25519_keypair_impl
#define vj_ed25519_seed_keypair vj_ed25519_seed_keypair_impl
#define vj_ed25519_sign vj_ed25519_sign_impl
#define vj_ed25519_verify vj_ed25519_verify_impl

namespace vj::crypto::sodium {


// ============================================================================
// MD5
// ============================================================================

void vj_md5_init(VjMD5Context* ctx) {
    vj_mb_md5_init(ctx);
}

void vj_md5_update(VjMD5Context* ctx, const uint8_t* data, size_t len) {
    vj_mb_md5_update(ctx, data, len);
}

void vj_md5_final(VjMD5Context* ctx, uint8_t digest[16]) {
    vj_mb_md5_final(ctx, digest);
}

void vj_md5(const uint8_t* data, size_t len, uint8_t digest[16]) {
    vj_mb_md5(data, len, digest);
}

// ============================================================================
// SHA-1
// ============================================================================

void vj_sha1_init(VjSHA1Context* ctx) {
    vj_mb_sha1_init(ctx);
}

void vj_sha1_update(VjSHA1Context* ctx, const uint8_t* data, size_t len) {
    vj_mb_sha1_update(ctx, data, len);
}

void vj_sha1_final(VjSHA1Context* ctx, uint8_t digest[20]) {
    vj_mb_sha1_final(ctx, digest);
}

void vj_sha1(const uint8_t* data, size_t len, uint8_t digest[20]) {
    vj_mb_sha1(data, len, digest);
}

// ============================================================================
// SHA-256 (libsodium)
// ============================================================================

void vj_sha256_init(VjSHA256Context* ctx) {
    if (ctx) {
        (void)crypto_hash_sha256_init((crypto_hash_sha256_state*)ctx);
    }
}

void vj_sha256_update(VjSHA256Context* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !data) {
        return;
    }
    (void)crypto_hash_sha256_update((crypto_hash_sha256_state*)ctx, data,
                                    (unsigned long long)len);
}

void vj_sha256_final(VjSHA256Context* ctx, uint8_t digest[32]) {
    if (!ctx || !digest) {
        return;
    }
    (void)crypto_hash_sha256_final((crypto_hash_sha256_state*)ctx, digest);
}

void vj_sha256(const uint8_t* data, size_t len, uint8_t digest[32]) {
    if (!digest) {
        return;
    }
    if (vj_sodium_init_once() != 0) {
        memset(digest, 0, 32);
        return;
    }
    (void)crypto_hash_sha256(digest, data, (unsigned long long)len);
}

// ============================================================================
// SHA-512 (libsodium)
// ============================================================================

void vj_sha512_init(VjSHA512Context* ctx) {
    if (!ctx) {
        return;
    }
#if defined(VJ_USE_MBEDTLS) && defined(VJ_USE_LIBSODIUM)
    ctx->use_mbedtls = 0;
    (void)crypto_hash_sha512_init(&ctx->u.sodium);
#else
    (void)crypto_hash_sha512_init((crypto_hash_sha512_state*)ctx);
#endif
}

void vj_sha512_update(VjSHA512Context* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !data) {
        return;
    }
#if defined(VJ_USE_MBEDTLS) && defined(VJ_USE_LIBSODIUM)
    (void)crypto_hash_sha512_update(&ctx->u.sodium, data, (unsigned long long)len);
#else
    (void)crypto_hash_sha512_update((crypto_hash_sha512_state*)ctx, data,
                                    (unsigned long long)len);
#endif
}

void vj_sha512_final(VjSHA512Context* ctx, uint8_t digest[64]) {
    if (!ctx || !digest) {
        return;
    }
#if defined(VJ_USE_MBEDTLS) && defined(VJ_USE_LIBSODIUM)
    (void)crypto_hash_sha512_final(&ctx->u.sodium, digest);
#else
    (void)crypto_hash_sha512_final((crypto_hash_sha512_state*)ctx, digest);
#endif
}

void vj_sha512(const uint8_t* data, size_t len, uint8_t digest[64]) {
    if (!digest) {
        return;
    }
    if (vj_sodium_init_once() != 0) {
        memset(digest, 0, 64);
        return;
    }
    (void)crypto_hash_sha512(digest, data, (unsigned long long)len);
}

// ============================================================================
// SHA-384 (mbedTLS native FIPS-384 when VJ_USE_MBEDTLS)
// ============================================================================

#ifdef VJ_USE_MBEDTLS
#endif

void vj_sha384_init(VjSHA512Context* ctx) {
#ifdef VJ_USE_MBEDTLS
    vj_mb_sha384_init(ctx);
#else
    if (!ctx) {
        return;
    }
    (void)crypto_hash_sha512_init((crypto_hash_sha512_state*)ctx);
    ctx->state[0] = 0xcbbb9d5dc1059ed8ULL;
    ctx->state[1] = 0x629a292a367cd507ULL;
    ctx->state[2] = 0x9159015a3070dd17ULL;
    ctx->state[3] = 0x152fecd8f70e5939ULL;
    ctx->state[4] = 0x67332667ffc00b31ULL;
    ctx->state[5] = 0x8eb44a8768581511ULL;
    ctx->state[6] = 0xdb0c2e0d64f98fa7ULL;
    ctx->state[7] = 0x47b5481dbefa4fa4ULL;
    ctx->count[0] = 0;
    ctx->count[1] = 0;
#endif
}

void vj_sha384_update(VjSHA512Context* ctx, const uint8_t* data, size_t len) {
#ifdef VJ_USE_MBEDTLS
    vj_mb_sha384_update(ctx, data, len);
#else
    vj_sha512_update(ctx, data, len);
#endif
}

void vj_sha384_final(VjSHA512Context* ctx, uint8_t digest[48]) {
#ifdef VJ_USE_MBEDTLS
    vj_mb_sha384_final(ctx, digest);
#else
    if (!ctx || !digest) {
        return;
    }
    uint8_t full_digest[64];
    vj_sha512_final(ctx, full_digest);
    memcpy(digest, full_digest, 48);
#endif
}

void vj_sha384(const uint8_t* data, size_t len, uint8_t digest[48]) {
#ifdef VJ_USE_MBEDTLS
    vj_mb_sha384(data, len, digest);
#else
    if (!digest) {
        return;
    }
    VjSHA512Context ctx;
    vj_sha384_init(&ctx);
    if (data && len > 0) {
        vj_sha384_update(&ctx, data, len);
    }
    vj_sha384_final(&ctx, digest);
#endif
}

// ============================================================================
// AES-256-GCM (libsodium)
// ============================================================================

static bool vj_aes256gcm_ready(void) {
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return crypto_aead_aes256gcm_is_available() != 0;
}

bool vj_aead_aes256gcm_encrypt(const uint8_t* key, // NOLINT(readability-function-size): stable public AEAD ABI.
                               const uint8_t* nonce,
                               const uint8_t* ad, size_t ad_len,
                               const uint8_t* plaintext, size_t plaintext_len,
                               uint8_t* ciphertext, size_t ciphertext_capacity,
                               size_t* ciphertext_len_out) {
    if (!key || !nonce || !plaintext || !ciphertext || !ciphertext_len_out) {
        return false;
    }
    *ciphertext_len_out = 0;
    if (plaintext_len > ciphertext_capacity ||
        crypto_aead_aes256gcm_ABYTES > ciphertext_capacity - plaintext_len) {
        return false;
    }
    if (!vj_aes256gcm_ready()) {
        return false;
    }

    unsigned long long clen = 0;
    if (crypto_aead_aes256gcm_encrypt(ciphertext, &clen, plaintext,
                                      (unsigned long long)plaintext_len,
                                      ad, (unsigned long long)ad_len,
                                      nullptr, nonce, key) != 0) {
        return false;
    }

    *ciphertext_len_out = (size_t)clen;
    return clen == (unsigned long long)plaintext_len + crypto_aead_aes256gcm_ABYTES;
}

bool vj_aead_aes256gcm_decrypt(const uint8_t* key, // NOLINT(readability-function-size): stable public AEAD ABI.
                               const uint8_t* nonce,
                               const uint8_t* ad, size_t ad_len,
                               const uint8_t* ciphertext, size_t ciphertext_len,
                               uint8_t* plaintext, size_t plaintext_capacity,
                               size_t* plaintext_len_out) {
    if (!key || !nonce || !ciphertext || !plaintext || !plaintext_len_out) {
        return false;
    }
    *plaintext_len_out = 0;
    if (ciphertext_len < crypto_aead_aes256gcm_ABYTES) {
        return false;
    }
    if (plaintext_capacity < ciphertext_len - crypto_aead_aes256gcm_ABYTES) {
        return false;
    }
    if (!vj_aes256gcm_ready()) {
        return false;
    }

    unsigned long long mlen = 0;
    if (crypto_aead_aes256gcm_decrypt(plaintext, &mlen, nullptr, ciphertext,
                                      (unsigned long long)ciphertext_len,
                                      ad, (unsigned long long)ad_len,
                                      nonce, key) != 0) {
        return false;
    }

    *plaintext_len_out = (size_t)mlen;
    return mlen == (unsigned long long)ciphertext_len - crypto_aead_aes256gcm_ABYTES;
}

bool vj_aes_init_encrypt(VjAESContext* ctx, VjAESKeySize key_size,
                         const uint8_t* key, VjAESMode mode, const uint8_t* iv) {
    if (!ctx || !key) {
        return false;
    }

    if (mode == VJ_AES_MODE_GCM) {
        if (!iv || key_size != VJ_AES_256 || !vj_aes256gcm_ready()) {
            return false;
        }

        memset(ctx, 0, sizeof(*ctx));
        ctx->backend = VJ_AES_BACKEND_GCM;
        ctx->mode = mode;
        ctx->decrypt = false;
        memcpy(ctx->u.gcm.key, key, VJ_AES256GCM_KEY_SIZE);
        memcpy(ctx->u.gcm.npub, iv, VJ_AES256GCM_NONCE_SIZE);
        if (crypto_aead_aes256gcm_beforenm(
                (crypto_aead_aes256gcm_state*)ctx->u.gcm.aead_state,
                ctx->u.gcm.key) != 0) {
            return false;
        }
        ctx->u.gcm.aead_ready = true;
        return true;
    }

    if (mode == VJ_AES_MODE_ECB) {
        return vj_mb_aes_init_encrypt(ctx, key_size, key, mode, iv);
    }
    if (!iv) {
        return false;
    }
    return vj_mb_aes_init_encrypt(ctx, key_size, key, mode, iv);
}

bool vj_aes_init_decrypt(VjAESContext* ctx, VjAESKeySize key_size,
                         const uint8_t* key, VjAESMode mode, const uint8_t* iv) {
    if (!ctx || !key) {
        return false;
    }

    if (mode == VJ_AES_MODE_GCM) {
        if (!vj_aes_init_encrypt(ctx, key_size, key, mode, iv)) {
            return false;
        }
        ctx->decrypt = true;
        return true;
    }

    if (mode == VJ_AES_MODE_ECB) {
        return vj_mb_aes_init_decrypt(ctx, key_size, key, mode, iv);
    }
    if (!iv) {
        return false;
    }
    return vj_mb_aes_init_decrypt(ctx, key_size, key, mode, iv);
}

bool vj_aes_encrypt(VjAESContext* ctx, const uint8_t* input,
                    uint8_t* output, size_t len) {
    if (!ctx || !input || !output || ctx->decrypt) {
        return false;
    }

    if (ctx->backend == VJ_AES_BACKEND_GCM) {
        if (!ctx->u.gcm.aead_ready || ctx->mode != VJ_AES_MODE_GCM) {
            return false;
        }

        unsigned long long clen = 0;
        if (crypto_aead_aes256gcm_encrypt_afternm(
                output, &clen, input, (unsigned long long)len,
                nullptr, 0, nullptr, ctx->u.gcm.npub,
                (const crypto_aead_aes256gcm_state*)ctx->u.gcm.aead_state) != 0) {
            return false;
        }

        return clen == (unsigned long long)len + crypto_aead_aes256gcm_ABYTES;
    }

    return vj_mb_aes_encrypt(ctx, input, output, len);
}

bool vj_aes_decrypt(VjAESContext* ctx, const uint8_t* input,
                    uint8_t* output, size_t len) {
    if (!ctx || !input || !output || !ctx->decrypt) {
        return false;
    }

    if (ctx->backend == VJ_AES_BACKEND_GCM) {
        if (!ctx->u.gcm.aead_ready || ctx->mode != VJ_AES_MODE_GCM) {
            return false;
        }
        if (len < crypto_aead_aes256gcm_ABYTES) {
            return false;
        }

        unsigned long long mlen = 0;
        if (crypto_aead_aes256gcm_decrypt_afternm(
                output, &mlen, nullptr, input, (unsigned long long)len,
                nullptr, 0, ctx->u.gcm.npub,
                (const crypto_aead_aes256gcm_state*)ctx->u.gcm.aead_state) != 0) {
            return false;
        }

        return mlen == (unsigned long long)len - crypto_aead_aes256gcm_ABYTES;
    }

    return vj_mb_aes_decrypt(ctx, input, output, len);
}

size_t vj_aes_encrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                             uint8_t* output, size_t output_capacity) {
    if (!ctx) {
        return 0;
    }

    if (ctx->backend == VJ_AES_BACKEND_GCM) {
        if (output_capacity < input_len + VJ_AES256GCM_TAG_SIZE) {
            return 0;
        }
        if (!vj_aes_encrypt(ctx, input, output, input_len)) {
            return 0;
        }
        return input_len + VJ_AES256GCM_TAG_SIZE;
    }

    return vj_mb_aes_encrypt_padded(ctx, input, input_len, output, output_capacity);
}

size_t vj_aes_decrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                             uint8_t* output, size_t output_capacity) {
    if (!ctx) {
        return 0;
    }

    if (ctx->backend == VJ_AES_BACKEND_GCM) {
        if (input_len < VJ_AES256GCM_TAG_SIZE) {
            return 0;
        }
        size_t const plaintext_len = input_len - VJ_AES256GCM_TAG_SIZE;
        if (output_capacity < plaintext_len) {
            return 0;
        }
        if (!vj_aes_decrypt(ctx, input, output, input_len)) {
            return 0;
        }
        return plaintext_len;
    }

    return vj_mb_aes_decrypt_padded(ctx, input, input_len, output, output_capacity);
}

// ============================================================================
// Base64 / Hex (libsodium)
// ============================================================================

size_t vj_tp_base64_encode_len(size_t input_len) {
    return sodium_base64_encoded_len(input_len, sodium_base64_VARIANT_ORIGINAL);
}

size_t vj_tp_base64_decode_len(const char* input, size_t input_len) {
    if (!input || input_len == 0) {
        return 0;
    }

    size_t padding = 0;
    if (input_len >= 1 && input[input_len - 1] == '=') {
        padding++;
    }
    if (input_len >= 2 && input[input_len - 2] == '=') {
        padding++;
    }

    return ((input_len / 4) * 3) - padding;
}

char* vj_tp_base64_encode(const uint8_t* data, size_t len, char* output, size_t output_size) {
    if (!data || !output) {
        return nullptr;
    }
    if (output_size < vj_tp_base64_encode_len(len)) {
        return nullptr;
    }
    if (vj_sodium_init_once() != 0) {
        return nullptr;
    }
    if (sodium_bin2base64(output, output_size, data, len,
                          sodium_base64_VARIANT_ORIGINAL) == nullptr) {
        return nullptr;
    }
    return output;
}

size_t vj_tp_base64_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size) {
    if (!input || !output || input_len == 0) {
        return 0;
    }
    if (vj_sodium_init_once() != 0) {
        return 0;
    }
    size_t bin_len = 0;
    if (sodium_base642bin(output, output_size, input, input_len, nullptr, &bin_len, nullptr,
                          sodium_base64_VARIANT_ORIGINAL) != 0) {
        return 0;
    }
    return bin_len;
}

char* vj_tp_base64_encode_alloc(const uint8_t* data, size_t len) {
    size_t const output_size = vj_tp_base64_encode_len(len);
    char* output = static_cast<char*>(vj_heap_alloc(output_size));
    if (!output) {
        return nullptr;
    }
    if (!vj_tp_base64_encode(data, len, output, output_size)) {
        vj_heap_free(output);
        return nullptr;
    }
    return output;
}

uint8_t* vj_tp_base64_decode_alloc(const char* input, size_t* output_len) {
    if (!input) {
        return nullptr;
    }
    size_t const input_len = strlen(input);
    size_t const expected = vj_tp_base64_decode_len(input, input_len);
    if (expected == 0) {
        return nullptr;
    }

    uint8_t* output = static_cast<uint8_t*>(vj_heap_alloc(expected + 1));
    if (!output) {
        return nullptr;
    }

    size_t const len = vj_tp_base64_decode(input, input_len, output, expected + 1);
    if (len == 0) {
        vj_heap_free(output);
        return nullptr;
    }

    if (output_len) {
        *output_len = len;
    }
    return output;
}

size_t vj_tp_base64url_decode_len(const char* input, size_t input_len) {
    if (!input || input_len == 0) {
        return 0;
    }

    size_t padding = 0;
    size_t const mod = input_len % 4;
    if (mod == 2) {
        padding = 2;
    } else if (mod == 3) {
        padding = 1;
    }

    return ((input_len / 4) * 3) - padding;
}

size_t vj_tp_base64url_decode(const char* input, size_t input_len,
                              uint8_t* output, size_t output_size) {
    if (!input || !output || input_len == 0) {
        return 0;
    }
    if (vj_sodium_init_once() != 0) {
        return 0;
    }
    size_t bin_len = 0;
    if (sodium_base642bin(output, output_size, input, input_len, nullptr, &bin_len, nullptr,
                          sodium_base64_VARIANT_URLSAFE_NO_PADDING) != 0) {
        return 0;
    }
    return bin_len;
}

size_t vj_tp_base64url_encode_len(size_t input_len) {
    return sodium_base64_encoded_len(input_len, sodium_base64_VARIANT_URLSAFE_NO_PADDING);
}

size_t vj_tp_base64url_encode(const uint8_t* data, size_t len,
                              char* output, size_t output_size) {
    if (!data || !output) {
        return 0;
    }
    if (output_size < vj_tp_base64url_encode_len(len)) {
        return 0;
    }
    if (vj_sodium_init_once() != 0) {
        return 0;
    }
    if (sodium_bin2base64(output, output_size, data, len,
                          sodium_base64_VARIANT_URLSAFE_NO_PADDING) == nullptr) {
        return 0;
    }
    return strlen(output);
}

char* vj_tp_hex_encode(const uint8_t* data, size_t len, char* output, size_t output_size) {
    if (!data || !output) {
        return nullptr;
    }
    if (output_size < (len * 2) + 1) {
        return nullptr;
    }
    if (vj_sodium_init_once() != 0) {
        return nullptr;
    }
    if (sodium_bin2hex(output, output_size, data, len) == nullptr) {
        return nullptr;
    }
    return output;
}

size_t vj_tp_hex_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size) {
    if (!input || !output || input_len == 0 || (input_len % 2) != 0) {
        return 0;
    }
    if (output_size < input_len / 2) {
        return 0;
    }
    if (vj_sodium_init_once() != 0) {
        return 0;
    }
    size_t bin_len = 0;
    if (sodium_hex2bin(output, output_size, input, input_len, nullptr, &bin_len, nullptr) != 0) {
        return 0;
    }
    return bin_len;
}

char* vj_tp_hex_encode_alloc(const uint8_t* data, size_t len) {
    char* output = static_cast<char*>(vj_heap_alloc((len * 2) + 1));
    if (!output) {
        return nullptr;
    }
    char* encoded = vj_tp_hex_encode(data, len, output, (len * 2) + 1);
    if (!encoded) {
        vj_heap_free(output);
    }
    return encoded;
}

uint8_t* vj_tp_hex_decode_alloc(const char* input, size_t* output_len) {
    if (!input) {
        return nullptr;
    }
    size_t const input_len = strlen(input);
    if (input_len == 0 || (input_len % 2) != 0) {
        return nullptr;
    }

    size_t const len = input_len / 2;
    uint8_t* output = static_cast<uint8_t*>(vj_heap_alloc(len));
    if (!output) {
        return nullptr;
    }

    size_t const decoded = vj_tp_hex_decode(input, input_len, output, len);
    if (decoded != len) {
        vj_heap_free(output);
        return nullptr;
    }

    if (output_len) {
        *output_len = len;
    }
    return output;
}

bool vj_tp_crypto_is_zero(const uint8_t* data, size_t len) {
    if (!data) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return sodium_is_zero(data, len) != 0;
}

// ============================================================================
// Argon2id password hashing (libsodium)
// ============================================================================

bool vj_pwhash_argon2id(const uint8_t* password, size_t password_len,
                        const uint8_t* salt, size_t salt_len,
                        unsigned long long opslimit, size_t memlimit,
                        uint8_t* key, size_t key_len) {
    if (!password || !salt || !key) {
        return false;
    }
    if (salt_len != crypto_pwhash_SALTBYTES) {
        return false;
    }
    if (key_len < crypto_pwhash_BYTES_MIN || key_len > crypto_pwhash_BYTES_MAX) {
        return false;
    }

    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return crypto_pwhash(key, key_len, (const char*)password, password_len,
                         salt, opslimit, memlimit,
                         crypto_pwhash_ALG_DEFAULT) == 0;
}

bool vj_pwhash_argon2id_interactive(const uint8_t* password, size_t password_len,
                                    const uint8_t* salt, size_t salt_len,
                                    uint8_t* key, size_t key_len) {
    return vj_pwhash_argon2id(password, password_len, salt, salt_len,
                              crypto_pwhash_OPSLIMIT_INTERACTIVE,
                              crypto_pwhash_MEMLIMIT_INTERACTIVE,
                              key, key_len);
}

bool vj_pwhash_argon2id_moderate(const uint8_t* password, size_t password_len,
                                 const uint8_t* salt, size_t salt_len,
                                 uint8_t* key, size_t key_len) {
    return vj_pwhash_argon2id(password, password_len, salt, salt_len,
                              crypto_pwhash_OPSLIMIT_MODERATE,
                              crypto_pwhash_MEMLIMIT_MODERATE,
                              key, key_len);
}

bool vj_pwhash_argon2id_sensitive(const uint8_t* password, size_t password_len,
                                  const uint8_t* salt, size_t salt_len,
                                  uint8_t* key, size_t key_len) {
    return vj_pwhash_argon2id(password, password_len, salt, salt_len,
                              crypto_pwhash_OPSLIMIT_SENSITIVE,
                              crypto_pwhash_MEMLIMIT_SENSITIVE,
                              key, key_len);
}

// ============================================================================
// XChaCha20-Poly1305 AEAD (libsodium IETF)
// ============================================================================

bool vj_aead_xchacha20poly1305_encrypt(const uint8_t* key, // NOLINT(readability-function-size): stable public AEAD ABI.
                                       const uint8_t* nonce,
                                       const uint8_t* ad, size_t ad_len,
                                       const uint8_t* plaintext, size_t plaintext_len,
                                       uint8_t* ciphertext, size_t ciphertext_capacity,
                                       size_t* ciphertext_len_out) {
    if (!key || !nonce || !plaintext || !ciphertext || !ciphertext_len_out) {
        return false;
    }
    *ciphertext_len_out = 0;
    if (plaintext_len > ciphertext_capacity ||
        crypto_aead_xchacha20poly1305_ietf_ABYTES > ciphertext_capacity - plaintext_len) {
        return false;
    }

    if (vj_sodium_init_once() != 0) {
        return false;
    }
    unsigned long long clen = 0;
    if (crypto_aead_xchacha20poly1305_ietf_encrypt(
            ciphertext, &clen, plaintext, (unsigned long long)plaintext_len,
            ad, (unsigned long long)ad_len, nullptr, nonce, key) != 0) {
        return false;
    }

    *ciphertext_len_out = (size_t)clen;
    return clen == (unsigned long long)plaintext_len +
                      crypto_aead_xchacha20poly1305_ietf_ABYTES;
}

bool vj_aead_xchacha20poly1305_decrypt(const uint8_t* key, // NOLINT(readability-function-size): stable public AEAD ABI.
                                       const uint8_t* nonce,
                                       const uint8_t* ad, size_t ad_len,
                                       const uint8_t* ciphertext, size_t ciphertext_len,
                                       uint8_t* plaintext, size_t plaintext_capacity,
                                       size_t* plaintext_len_out) {
    if (!key || !nonce || !ciphertext || !plaintext || !plaintext_len_out) {
        return false;
    }
    *plaintext_len_out = 0;
    if (ciphertext_len < crypto_aead_xchacha20poly1305_ietf_ABYTES) {
        return false;
    }
    if (plaintext_capacity < ciphertext_len - crypto_aead_xchacha20poly1305_ietf_ABYTES) {
        return false;
    }

    if (vj_sodium_init_once() != 0) {
        return false;
    }
    unsigned long long mlen = 0;
    if (crypto_aead_xchacha20poly1305_ietf_decrypt(
            plaintext, &mlen, nullptr, ciphertext, (unsigned long long)ciphertext_len,
            ad, (unsigned long long)ad_len, nonce, key) != 0) {
        return false;
    }

    *plaintext_len_out = (size_t)mlen;
    return mlen == (unsigned long long)ciphertext_len -
                   crypto_aead_xchacha20poly1305_ietf_ABYTES;
}

// ============================================================================
// Ed25519 signatures (libsodium)
// ============================================================================

bool vj_ed25519_keypair(uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                        uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES]) {
    if (!public_key || !secret_key) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return crypto_sign_ed25519_keypair(public_key, secret_key) == 0;
}

bool vj_ed25519_seed_keypair(uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                             uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES],
                             const uint8_t seed[VJ_ED25519_SEEDBYTES]) {
    if (!public_key || !secret_key || !seed) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return crypto_sign_ed25519_seed_keypair(public_key, secret_key, seed) == 0;
}

bool vj_ed25519_sign(uint8_t signature[VJ_ED25519_SIGNATUREBYTES],
                     const uint8_t* message, size_t message_len,
                     const uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES]) {
    if (!signature || !message || !secret_key) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    unsigned long long siglen = 0;
    return crypto_sign_ed25519_detached(signature, &siglen, message,
                                        (unsigned long long)message_len,
                                        secret_key) == 0 &&
           siglen == crypto_sign_ed25519_BYTES;
}

bool vj_ed25519_verify(const uint8_t signature[VJ_ED25519_SIGNATUREBYTES],
                       const uint8_t* message, size_t message_len,
                       const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES]) {
    if (!signature || !message || !public_key) {
        return false;
    }
    if (vj_sodium_init_once() != 0) {
        return false;
    }
    return crypto_sign_ed25519_verify_detached(signature, message,
                                               (unsigned long long)message_len,
                                               public_key) == 0;
}

} // namespace vj::crypto::sodium

#undef vj_md5_init
#undef vj_md5_update
#undef vj_md5_final
#undef vj_md5
#undef vj_sha1_init
#undef vj_sha1_update
#undef vj_sha1_final
#undef vj_sha1
#undef vj_sha256_init
#undef vj_sha256_update
#undef vj_sha256_final
#undef vj_sha256
#undef vj_sha512_init
#undef vj_sha512_update
#undef vj_sha512_final
#undef vj_sha512
#undef vj_sha384_init
#undef vj_sha384_update
#undef vj_sha384_final
#undef vj_sha384
#undef vj_aead_aes256gcm_encrypt
#undef vj_aead_aes256gcm_decrypt
#undef vj_aes_init_encrypt
#undef vj_aes_init_decrypt
#undef vj_aes_encrypt
#undef vj_aes_decrypt
#undef vj_aes_encrypt_padded
#undef vj_aes_decrypt_padded
#undef vj_tp_base64_encode_len
#undef vj_tp_base64_decode_len
#undef vj_tp_base64_encode
#undef vj_tp_base64_decode
#undef vj_tp_base64_encode_alloc
#undef vj_tp_base64_decode_alloc
#undef vj_tp_base64url_decode_len
#undef vj_tp_base64url_decode
#undef vj_tp_base64url_encode_len
#undef vj_tp_base64url_encode
#undef vj_tp_hex_encode
#undef vj_tp_hex_decode
#undef vj_tp_hex_encode_alloc
#undef vj_tp_hex_decode_alloc
#undef vj_tp_crypto_is_zero
#undef vj_pwhash_argon2id
#undef vj_pwhash_argon2id_interactive
#undef vj_pwhash_argon2id_moderate
#undef vj_pwhash_argon2id_sensitive
#undef vj_aead_xchacha20poly1305_encrypt
#undef vj_aead_xchacha20poly1305_decrypt
#undef vj_ed25519_keypair
#undef vj_ed25519_seed_keypair
#undef vj_ed25519_sign
#undef vj_ed25519_verify

#endif /* VJ_USE_LIBSODIUM */
