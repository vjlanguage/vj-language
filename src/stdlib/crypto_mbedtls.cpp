/**
 * @file crypto_mbedtls.cpp
 * @brief mbedTLS 3.6 backends for legacy digests, HMAC, HKDF, and RFC PBKDF2.
 */
#ifdef VJ_USE_MBEDTLS

#include "crypto_mbedtls_internal.hpp"
#include "vj/crypto.hpp"
#include "vj/crypto_mbedtls_impl.hpp"


#include "mbedtls/hkdf.h"
#include "mbedtls/md.h"
#include "mbedtls/md5.h"
#include "mbedtls/cipher.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/sha1.h"
#include "mbedtls/sha512.h"
#include "mbedtls/rsa.h"
#include "mbedtls/pk.h"
#include "mbedtls/ecp.h"
#include "mbedtls/asn1.h"
#include "mbedtls/asn1write.h"
#include "mbedtls/bignum.h"
#include "mbedtls/ecdsa.h"

#include <cstring>
#include <cstdint>

#define VJ_ES256_SIGNATURE_BYTES 64u
#define VJ_ES256_P256_COORD_BYTES 32u
#define VJ_ES256_DER_SIG_MAX 128u

#define VJ_ES384_SIGNATURE_BYTES 96u
#define VJ_ES384_P384_COORD_BYTES 48u
#define VJ_ES384_DER_SIG_MAX 160u

#define vj_mbedtls_init_once vj_mbedtls_init_once_impl
#define vj_mb_hmac_supported vj_mb_hmac_supported_impl
#define vj_mb_hkdf_supported vj_mb_hkdf_supported_impl
#define vj_mb_hmac_init vj_mb_hmac_init_impl
#define vj_mb_hmac_update vj_mb_hmac_update_impl
#define vj_mb_hmac_final vj_mb_hmac_final_impl
#define vj_mb_hmac vj_mb_hmac_impl
#define vj_mb_hkdf_extract vj_mb_hkdf_extract_impl
#define vj_mb_hkdf_expand vj_mb_hkdf_expand_impl
#define vj_mb_md5_init vj_mb_md5_init_impl
#define vj_mb_md5_update vj_mb_md5_update_impl
#define vj_mb_md5_final vj_mb_md5_final_impl
#define vj_mb_md5 vj_mb_md5_impl
#define vj_mb_sha1_init vj_mb_sha1_init_impl
#define vj_mb_sha1_update vj_mb_sha1_update_impl
#define vj_mb_sha1_final vj_mb_sha1_final_impl
#define vj_mb_sha1 vj_mb_sha1_impl
#define vj_mb_pbkdf2_hmac vj_mb_pbkdf2_hmac_impl
#define vj_mb_sha384_init vj_mb_sha384_init_impl
#define vj_mb_sha384_update vj_mb_sha384_update_impl
#define vj_mb_sha384_final vj_mb_sha384_final_impl
#define vj_mb_sha384 vj_mb_sha384_impl
#define vj_mb_aes_context_free vj_mb_aes_context_free_impl
#define vj_mb_aes_init_encrypt vj_mb_aes_init_encrypt_impl
#define vj_mb_aes_init_decrypt vj_mb_aes_init_decrypt_impl
#define vj_mb_aes_encrypt vj_mb_aes_encrypt_impl
#define vj_mb_aes_decrypt vj_mb_aes_decrypt_impl
#define vj_mb_aes_encrypt_padded vj_mb_aes_encrypt_padded_impl
#define vj_mb_aes_decrypt_padded vj_mb_aes_decrypt_padded_impl

namespace vj::crypto::mbedtls {

static int vj_mbedtls_ready;

void vj_mbedtls_init_once(void) {
    vj_mbedtls_ready = 1;
    (void)vj_mbedtls_ready;
}

static mbedtls_md_type_t vj_mb_md_type_all(VjHashAlgorithm algo) {
    switch (algo) {
        case VJ_HASH_MD5:    return MBEDTLS_MD_MD5;
        case VJ_HASH_SHA1:   return MBEDTLS_MD_SHA1;
        case VJ_HASH_SHA256: return MBEDTLS_MD_SHA256;
        case VJ_HASH_SHA384: return MBEDTLS_MD_SHA384;
        case VJ_HASH_SHA512: return MBEDTLS_MD_SHA512;
        default:             return MBEDTLS_MD_NONE;
    }
}

static mbedtls_md_type_t vj_mb_md_type(VjHashAlgorithm algo) {
    switch (algo) {
        case VJ_HASH_MD5:
        case VJ_HASH_SHA1:
        case VJ_HASH_SHA384:
            return vj_mb_md_type_all(algo);
        default:
            return MBEDTLS_MD_NONE;
    }
}

bool vj_mb_hmac_supported(VjHashAlgorithm algo) {
    return vj_mb_md_type(algo) != MBEDTLS_MD_NONE;
}

bool vj_mb_hkdf_supported(VjHashAlgorithm algo) {
    return vj_mb_hmac_supported(algo);
}

static const mbedtls_md_info_t* vj_mb_md_info(VjHashAlgorithm algo) {
    mbedtls_md_type_t const md_type = vj_mb_md_type(algo);
    if (md_type == MBEDTLS_MD_NONE) {
        return nullptr;
    }
    return mbedtls_md_info_from_type(md_type);
}

static void vj_mb_md_context_free(mbedtls_md_context_t* ctx) {
    if (!ctx) {
        return;
    }
    mbedtls_md_free(ctx);
    memset(ctx, 0, sizeof(*ctx));
}

void vj_mb_hmac_init(VjHMACContext* ctx, VjHashAlgorithm algo,
                     const uint8_t* key, size_t key_len) {
    if (!ctx || !key) {
        return;
    }

    ctx->algo = algo;
    ctx->active = false;
    ctx->backend = VJ_HMAC_BACKEND_MBEDTLS;

    const mbedtls_md_info_t* info = vj_mb_md_info(algo);
    if (!info) {
        return;
    }

    vj_mbedtls_init_once();
    mbedtls_md_init(&ctx->state.md);
    if (mbedtls_md_setup(&ctx->state.md, info, 1) != 0) {
        vj_mb_md_context_free(&ctx->state.md);
        return;
    }
    if (mbedtls_md_hmac_starts(&ctx->state.md, key, key_len) != 0) {
        vj_mb_md_context_free(&ctx->state.md);
        return;
    }
    ctx->active = true;
}

void vj_mb_hmac_update(VjHMACContext* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !ctx->active || ctx->backend != VJ_HMAC_BACKEND_MBEDTLS || !data || len == 0) {
        return;
    }
    if (mbedtls_md_hmac_update(&ctx->state.md, data, len) != 0) {
        vj_mb_md_context_free(&ctx->state.md);
        ctx->active = false;
    }
}

void vj_mb_hmac_final(VjHMACContext* ctx, uint8_t* mac) {
    if (!ctx || !mac || !ctx->active || ctx->backend != VJ_HMAC_BACKEND_MBEDTLS) {
        return;
    }
    const int status = mbedtls_md_hmac_finish(&ctx->state.md, mac);
    if (status != 0) {
        const size_t digest_size = vj_hash_digest_size(ctx->algo);
        if (digest_size != 0) {
            sodium_memzero(mac, digest_size);
        }
    }
    vj_mb_md_context_free(&ctx->state.md);
    ctx->active = false;
}

bool vj_mb_hmac(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                const uint8_t* data, size_t data_len, uint8_t* mac) {
    if (!key || !mac) {
        return false;
    }

    const mbedtls_md_info_t* info = vj_mb_md_info(algo);
    if (!info) {
        return false;
    }

    vj_mbedtls_init_once();
    return mbedtls_md_hmac(info, key, key_len, data, data_len, mac) == 0;
}

bool vj_mb_hkdf_extract(VjHashAlgorithm algo,
                        const uint8_t* salt, size_t salt_len,
                        const uint8_t* ikm, size_t ikm_len,
                        uint8_t* prk) {
    if (!ikm || !prk) {
        return false;
    }

    const mbedtls_md_info_t* info = vj_mb_md_info(algo);
    if (!info) {
        return false;
    }

    vj_mbedtls_init_once();
    return mbedtls_hkdf_extract(info, salt, salt_len, ikm, ikm_len, prk) == 0;
}

bool vj_mb_hkdf_expand(VjHashAlgorithm algo,
                       const uint8_t* prk, size_t prk_len,
                       const uint8_t* info, size_t info_len,
                       uint8_t* okm, size_t okm_len) {
    if (!prk || !okm) {
        return false;
    }

    const mbedtls_md_info_t* info_md = vj_mb_md_info(algo);
    if (!info_md) {
        return false;
    }

    vj_mbedtls_init_once();
    return mbedtls_hkdf_expand(info_md, prk, prk_len, info, info_len, okm, okm_len) == 0;
}

void vj_mb_md5_init(VjMD5Context* ctx) {
    if (!ctx) {
        return;
    }
    vj_mbedtls_init_once();
    mbedtls_md5_init(ctx);
    (void)mbedtls_md5_starts(ctx);
}

void vj_mb_md5_update(VjMD5Context* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !data || len == 0) {
        return;
    }
    (void)mbedtls_md5_update(ctx, data, len);
}

void vj_mb_md5_final(VjMD5Context* ctx, uint8_t digest[16]) {
    if (!ctx || !digest) {
        return;
    }
    (void)mbedtls_md5_finish(ctx, digest);
    mbedtls_md5_free(ctx);
}

void vj_mb_md5(const uint8_t* data, size_t len, uint8_t digest[16]) {
    if (!digest) {
        return;
    }
    VjMD5Context ctx;
    vj_mb_md5_init(&ctx);
    if (data && len > 0) {
        vj_mb_md5_update(&ctx, data, len);
    }
    vj_mb_md5_final(&ctx, digest);
}

void vj_mb_sha1_init(VjSHA1Context* ctx) {
    if (!ctx) {
        return;
    }
    vj_mbedtls_init_once();
    mbedtls_sha1_init(ctx);
    (void)mbedtls_sha1_starts(ctx);
}

void vj_mb_sha1_update(VjSHA1Context* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !data || len == 0) {
        return;
    }
    (void)mbedtls_sha1_update(ctx, data, len);
}

void vj_mb_sha1_final(VjSHA1Context* ctx, uint8_t digest[20]) {
    if (!ctx || !digest) {
        return;
    }
    (void)mbedtls_sha1_finish(ctx, digest);
    mbedtls_sha1_free(ctx);
}

void vj_mb_sha1(const uint8_t* data, size_t len, uint8_t digest[20]) {
    if (!digest) {
        return;
    }
    VjSHA1Context ctx;
    vj_mb_sha1_init(&ctx);
    if (data && len > 0) {
        vj_mb_sha1_update(&ctx, data, len);
    }
    vj_mb_sha1_final(&ctx, digest);
}

bool vj_mb_pbkdf2_hmac(VjHashAlgorithm algo,
                       const uint8_t* password, size_t password_len,
                       const uint8_t* salt, size_t salt_len, uint32_t iterations,
                       uint8_t* key, size_t key_len) {
    if (!password || !key || iterations == 0 || key_len == 0) {
        return false;
    }
    if (key_len > UINT32_MAX) {
        return false;
    }

    mbedtls_md_type_t const md_type = vj_mb_md_type_all(algo);
    if (md_type == MBEDTLS_MD_NONE) {
        return false;
    }

    vj_mbedtls_init_once();
    return mbedtls_pkcs5_pbkdf2_hmac_ext(md_type, password, password_len,
                                         salt, salt_len, iterations,
                                         (uint32_t)key_len, key) == 0;
}

void vj_mb_sha384_init(VjSHA512Context* ctx) {
    if (!ctx) {
        return;
    }
    vj_mbedtls_init_once();
    ctx->use_mbedtls = 1;
    mbedtls_sha512_init(&ctx->u.mbedtls);
    (void)mbedtls_sha512_starts(&ctx->u.mbedtls, 1);
}

void vj_mb_sha384_update(VjSHA512Context* ctx, const uint8_t* data, size_t len) {
    if (!ctx || !data || len == 0) {
        return;
    }
    (void)mbedtls_sha512_update(&ctx->u.mbedtls, data, len);
}

void vj_mb_sha384_final(VjSHA512Context* ctx, uint8_t digest[48]) {
    if (!ctx || !digest) {
        return;
    }
    (void)mbedtls_sha512_finish(&ctx->u.mbedtls, digest);
    mbedtls_sha512_free(&ctx->u.mbedtls);
    ctx->use_mbedtls = 0;
}

void vj_mb_sha384(const uint8_t* data, size_t len, uint8_t digest[48]) {
    if (!digest) {
        return;
    }
    VjSHA512Context ctx;
    vj_mb_sha384_init(&ctx);
    if (data && len > 0) {
        vj_mb_sha384_update(&ctx, data, len);
    }
    vj_mb_sha384_final(&ctx, digest);
}

static mbedtls_cipher_type_t vj_mb_aes_cipher_type(VjAESKeySize key_size, VjAESMode mode) {
    switch (mode) {
        case VJ_AES_MODE_ECB:
            switch (key_size) {
                case VJ_AES_128: return MBEDTLS_CIPHER_AES_128_ECB;
                case VJ_AES_192: return MBEDTLS_CIPHER_AES_192_ECB;
                case VJ_AES_256: return MBEDTLS_CIPHER_AES_256_ECB;
                default:         return MBEDTLS_CIPHER_NONE;
            }
        case VJ_AES_MODE_CBC:
            switch (key_size) {
                case VJ_AES_128: return MBEDTLS_CIPHER_AES_128_CBC;
                case VJ_AES_192: return MBEDTLS_CIPHER_AES_192_CBC;
                case VJ_AES_256: return MBEDTLS_CIPHER_AES_256_CBC;
                default:         return MBEDTLS_CIPHER_NONE;
            }
        case VJ_AES_MODE_CTR:
            switch (key_size) {
                case VJ_AES_128: return MBEDTLS_CIPHER_AES_128_CTR;
                case VJ_AES_192: return MBEDTLS_CIPHER_AES_192_CTR;
                case VJ_AES_256: return MBEDTLS_CIPHER_AES_256_CTR;
                default:         return MBEDTLS_CIPHER_NONE;
            }
        default:
            return MBEDTLS_CIPHER_NONE;
    }
}

void vj_mb_aes_context_free(VjAESContext* ctx) {
    if (!ctx || ctx->backend != VJ_AES_BACKEND_LEGACY) {
        return;
    }
    mbedtls_cipher_free(&ctx->u.cipher);
    memset(&ctx->u.cipher, 0, sizeof(ctx->u.cipher));
    ctx->backend = 0;
}

static bool vj_mb_aes_init(VjAESContext* ctx, VjAESKeySize key_size,
                           const uint8_t* key, VjAESMode mode, const uint8_t* iv,
                           int cipher_op) {
    if (!ctx || !key) {
        return false;
    }
    if (mode != VJ_AES_MODE_ECB && mode != VJ_AES_MODE_CBC && mode != VJ_AES_MODE_CTR) {
        return false;
    }

    mbedtls_cipher_type_t const cipher_type = vj_mb_aes_cipher_type(key_size, mode);
    if (cipher_type == MBEDTLS_CIPHER_NONE) {
        return false;
    }

    const mbedtls_cipher_info_t* info = mbedtls_cipher_info_from_type(cipher_type);
    if (!info) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_cipher_init(&ctx->u.cipher);
    if (mbedtls_cipher_setup(&ctx->u.cipher, info) != 0) {
        vj_mb_aes_context_free(ctx);
        return false;
    }

    unsigned int const key_bits = (unsigned int)key_size;
    if (mbedtls_cipher_setkey(&ctx->u.cipher, key, static_cast<int>(key_bits), static_cast<mbedtls_operation_t>(cipher_op)) != 0) {
        vj_mb_aes_context_free(ctx);
        return false;
    }

    if (mode != VJ_AES_MODE_ECB) {
        if (!iv) {
            vj_mb_aes_context_free(ctx);
            return false;
        }
        if (mbedtls_cipher_set_iv(&ctx->u.cipher, iv, 16) != 0) {
            vj_mb_aes_context_free(ctx);
            return false;
        }
    }

    if (mode == VJ_AES_MODE_CBC) {
        if (mbedtls_cipher_set_padding_mode(&ctx->u.cipher, MBEDTLS_PADDING_NONE) != 0) {
            vj_mb_aes_context_free(ctx);
            return false;
        }
    }

    if (mbedtls_cipher_reset(&ctx->u.cipher) != 0) {
        vj_mb_aes_context_free(ctx);
        return false;
    }

    ctx->backend = VJ_AES_BACKEND_LEGACY;
    ctx->mode = mode;
    ctx->decrypt = cipher_op == MBEDTLS_DECRYPT;
    return true;
}

bool vj_mb_aes_init_encrypt(VjAESContext* ctx, VjAESKeySize key_size,
                            const uint8_t* key, VjAESMode mode, const uint8_t* iv) {
    if (ctx) {
        memset(ctx, 0, sizeof(*ctx));
    }
    return vj_mb_aes_init(ctx, key_size, key, mode, iv, MBEDTLS_ENCRYPT);
}

bool vj_mb_aes_init_decrypt(VjAESContext* ctx, VjAESKeySize key_size,
                            const uint8_t* key, VjAESMode mode, const uint8_t* iv) {
    if (ctx) {
        memset(ctx, 0, sizeof(*ctx));
    }
    return vj_mb_aes_init(ctx, key_size, key, mode, iv, MBEDTLS_DECRYPT);
}

static bool vj_mb_aes_crypt(VjAESContext* ctx, const uint8_t* input,
                            uint8_t* output, size_t len) {
    if (!ctx || ctx->backend != VJ_AES_BACKEND_LEGACY || !input || !output || len == 0) {
        return false;
    }
    if (len % 16 != 0) {
        return false;
    }

    if (mbedtls_cipher_reset(&ctx->u.cipher) != 0) {
        return false;
    }

    size_t olen = 0;
    if (mbedtls_cipher_update(&ctx->u.cipher, input, len, output, &olen) != 0) {
        return false;
    }

    size_t finish_len = 0;
    if (mbedtls_cipher_finish(&ctx->u.cipher, output + olen, &finish_len) != 0) {
        return false;
    }

    return olen + finish_len == len;
}

bool vj_mb_aes_encrypt(VjAESContext* ctx, const uint8_t* input,
                       uint8_t* output, size_t len) {
    if (!ctx || ctx->decrypt) {
        return false;
    }
    return vj_mb_aes_crypt(ctx, input, output, len);
}

bool vj_mb_aes_decrypt(VjAESContext* ctx, const uint8_t* input,
                       uint8_t* output, size_t len) {
    if (!ctx || !ctx->decrypt) {
        return false;
    }
    return vj_mb_aes_crypt(ctx, input, output, len);
}

size_t vj_mb_aes_encrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                                uint8_t* output, size_t output_capacity) {
    if (!ctx || ctx->mode == VJ_AES_MODE_GCM) {
        return 0;
    }
    size_t const padded_len = ((input_len / 16) + 1) * 16;
    if (output_capacity < padded_len) {
        return 0;
    }

    memcpy(output, input, input_len);
    uint8_t const pad_value = (uint8_t)(padded_len - input_len);
    for (size_t i = input_len; i < padded_len; i++) {
        output[i] = pad_value;
    }

    if (!vj_mb_aes_encrypt(ctx, output, output, padded_len)) {
        return 0;
    }
    return padded_len;
}

size_t vj_mb_aes_decrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                                uint8_t* output, size_t output_capacity) {
    if (!ctx || ctx->mode == VJ_AES_MODE_GCM) {
        return 0;
    }
    if (input_len % 16 != 0 || input_len == 0 || output_capacity < input_len) {
        return 0;
    }

    if (!vj_mb_aes_decrypt(ctx, input, output, input_len)) {
        return 0;
    }

    uint8_t const pad_value = output[input_len - 1];
    if (pad_value == 0 || pad_value > 16) {
        return 0;
    }
    for (size_t i = 0; i < pad_value; i++) {
        if (output[input_len - 1 - i] != pad_value) {
            return 0;
        }
    }
    return input_len - pad_value;
}

} // namespace vj::crypto::mbedtls

#undef vj_mbedtls_init_once
#undef vj_mb_hmac_supported
#undef vj_mb_hkdf_supported
#undef vj_mb_hmac_init
#undef vj_mb_hmac_update
#undef vj_mb_hmac_final
#undef vj_mb_hmac
#undef vj_mb_hkdf_extract
#undef vj_mb_hkdf_expand
#undef vj_mb_md5_init
#undef vj_mb_md5_update
#undef vj_mb_md5_final
#undef vj_mb_md5
#undef vj_mb_sha1_init
#undef vj_mb_sha1_update
#undef vj_mb_sha1_final
#undef vj_mb_sha1
#undef vj_mb_pbkdf2_hmac
#undef vj_mb_sha384_init
#undef vj_mb_sha384_update
#undef vj_mb_sha384_final
#undef vj_mb_sha384
#undef vj_mb_aes_context_free
#undef vj_mb_aes_init_encrypt
#undef vj_mb_aes_init_decrypt
#undef vj_mb_aes_encrypt
#undef vj_mb_aes_decrypt
#undef vj_mb_aes_encrypt_padded
#undef vj_mb_aes_decrypt_padded

#define vj_rsa_public_key_init vj_rsa_public_key_init_impl
#define vj_rsa_public_key_free vj_rsa_public_key_free_impl
#define vj_rsa_modulus_bytes vj_rsa_modulus_bytes_impl
#define vj_rsa_public_from_raw vj_rsa_public_from_raw_impl
#define vj_rsa_verify_sha256_pkcs1 vj_rsa_verify_sha256_pkcs1_impl
#define vj_rsa_public_from_spki_der vj_rsa_public_from_spki_der_impl
#define vj_rsa_public_from_pem vj_rsa_public_from_pem_impl
#define vj_rsa_public_from_jwk_base64url vj_rsa_public_from_jwk_base64url_impl
#define vj_rsa_private_key_init vj_rsa_private_key_init_impl
#define vj_rsa_private_key_free vj_rsa_private_key_free_impl
#define vj_rsa_private_from_pkcs8_der vj_rsa_private_from_pkcs8_der_impl
#define vj_rsa_private_from_pem vj_rsa_private_from_pem_impl
#define vj_rsa_public_from_private vj_rsa_public_from_private_impl
#define vj_rsa_sign_sha256_pkcs1 vj_rsa_sign_sha256_pkcs1_impl
#define vj_rsa_sign_rs256 vj_rsa_sign_rs256_impl
#define vj_rsa_verify_sha256_pss vj_rsa_verify_sha256_pss_impl
#define vj_rsa_sign_sha256_pss vj_rsa_sign_sha256_pss_impl
#define vj_rsa_sign_ps256 vj_rsa_sign_ps256_impl
#define vj_rsa_oaep_sha256_encrypt vj_rsa_oaep_sha256_encrypt_impl
#define vj_rsa_oaep_sha256_decrypt vj_rsa_oaep_sha256_decrypt_impl
#define vj_rsa_oaep_sha1_encrypt vj_rsa_oaep_sha1_encrypt_impl
#define vj_rsa_oaep_sha1_decrypt vj_rsa_oaep_sha1_decrypt_impl
#define vj_rsa_pkcs1_v15_encrypt vj_rsa_pkcs1_v15_encrypt_impl
#define vj_rsa_pkcs1_v15_decrypt vj_rsa_pkcs1_v15_decrypt_impl
#define vj_es256_key_init vj_es256_key_init_impl
#define vj_es256_key_free vj_es256_key_free_impl
#define vj_es256_public_from_spki_der vj_es256_public_from_spki_der_impl
#define vj_es256_public_from_pem vj_es256_public_from_pem_impl
#define vj_es256_private_from_pkcs8_der vj_es256_private_from_pkcs8_der_impl
#define vj_es256_private_from_pem vj_es256_private_from_pem_impl
#define vj_es256_verify_sha256 vj_es256_verify_sha256_impl
#define vj_es256_sign_sha256 vj_es256_sign_sha256_impl
#define vj_es256_sign_es256 vj_es256_sign_es256_impl
#define vj_es384_key_init vj_es384_key_init_impl
#define vj_es384_key_free vj_es384_key_free_impl
#define vj_es384_public_from_spki_der vj_es384_public_from_spki_der_impl
#define vj_es384_public_from_pem vj_es384_public_from_pem_impl
#define vj_es384_private_from_pkcs8_der vj_es384_private_from_pkcs8_der_impl
#define vj_es384_private_from_pem vj_es384_private_from_pem_impl
#define vj_es384_verify_sha384 vj_es384_verify_sha384_impl
#define vj_es384_sign_sha384 vj_es384_sign_sha384_impl
#define vj_es384_sign_es384 vj_es384_sign_es384_impl

namespace vj::crypto::mbedtls {


// ============================================================================
// RSA PKCS#1 v1.5 verify (tier A: raw n/e import)
// ============================================================================

#define VJ_RSA_MIN_MODULUS_BYTES 64u
#define VJ_RSA_MAX_MODULUS_BYTES 512u

void vj_rsa_public_key_init(VjRSAPublicKey* key) {
    if (!key) {
        return;
    }
    memset(key, 0, sizeof(*key));
    mbedtls_rsa_init(&key->rsa);
}

void vj_rsa_public_key_free(VjRSAPublicKey* key) {
    if (!key) {
        return;
    }
    mbedtls_rsa_free(&key->rsa);
    memset(key, 0, sizeof(*key));
}

size_t vj_rsa_modulus_bytes(const VjRSAPublicKey* key) {
    if (!key || !key->ready) {
        return 0;
    }
    return mbedtls_rsa_get_len(&key->rsa);
}

bool vj_rsa_public_from_raw(VjRSAPublicKey* key,
                            const uint8_t* modulus, size_t modulus_len,
                            const uint8_t* exponent, size_t exponent_len) {
    if (!key || !modulus || !exponent || modulus_len == 0 || exponent_len == 0) {
        return false;
    }
    if (modulus_len < VJ_RSA_MIN_MODULUS_BYTES ||
        modulus_len > VJ_RSA_MAX_MODULUS_BYTES ||
        exponent_len > 8) {
        return false;
    }

    vj_rsa_public_key_free(key);
    vj_rsa_public_key_init(key);
    vj_mbedtls_init_once();

    if (mbedtls_rsa_set_padding(&key->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0) {
        vj_rsa_public_key_free(key);
        return false;
    }

    if (mbedtls_rsa_import_raw(&key->rsa,
                               modulus, modulus_len,
                               nullptr, 0,
                               nullptr, 0,
                               nullptr, 0,
                               exponent, exponent_len) != 0) {
        vj_rsa_public_key_free(key);
        return false;
    }

    if (mbedtls_rsa_complete(&key->rsa) != 0 ||
        mbedtls_rsa_check_pubkey(&key->rsa) != 0) {
        vj_rsa_public_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_rsa_verify_sha256_pkcs1(const VjRSAPublicKey* key,
                                const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                const uint8_t* signature, size_t signature_len) {
    if (!key || !key->ready || !hash || !signature) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (signature_len != modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    return mbedtls_rsa_pkcs1_verify(rsa,
                                    MBEDTLS_MD_SHA256,
                                    VJ_SHA256_DIGEST_SIZE,
                                    hash,
                                    signature) == 0;
}

static bool vj_rsa_public_from_pk(VjRSAPublicKey* key, mbedtls_pk_context* pk) {
    if (!key || !pk || mbedtls_pk_get_type(pk) != MBEDTLS_PK_RSA) {
        return false;
    }

    vj_rsa_public_key_free(key);
    vj_rsa_public_key_init(key);
    vj_mbedtls_init_once();

    mbedtls_rsa_context const* rsa = mbedtls_pk_rsa(*pk);
    if (mbedtls_rsa_copy(&key->rsa, rsa) != 0) {
        vj_rsa_public_key_free(key);
        return false;
    }

    if (mbedtls_rsa_set_padding(&key->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0 ||
        mbedtls_rsa_check_pubkey(&key->rsa) != 0) {
        vj_rsa_public_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_rsa_public_from_spki_der(VjRSAPublicKey* key,
                                 const uint8_t* der, size_t der_len) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_mbedtls_init_once();

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);

    if (mbedtls_pk_parse_public_key(&pk, der, der_len) != 0) {
        mbedtls_pk_free(&pk);
        return false;
    }

    bool const ok = vj_rsa_public_from_pk(key, &pk);
    mbedtls_pk_free(&pk);
    return ok;
}

bool vj_rsa_public_from_pem(VjRSAPublicKey* key, const char* pem) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_rsa_public_from_spki_der(key, (const uint8_t*)pem, pem_len + 1);
}

bool vj_rsa_public_from_jwk_base64url(VjRSAPublicKey* key,
                                      const char* n_b64url, size_t n_b64url_len,
                                      const char* e_b64url, size_t e_b64url_len) {
    if (!key || !n_b64url || !e_b64url || n_b64url_len == 0 || e_b64url_len == 0) {
        return false;
    }

    uint8_t modulus[VJ_RSA_MAX_MODULUS_BYTES];
    uint8_t exponent[8];

    size_t const modulus_len =
        vj_base64url_decode(n_b64url, n_b64url_len, modulus, sizeof(modulus));
    size_t const exponent_len =
        vj_base64url_decode(e_b64url, e_b64url_len, exponent, sizeof(exponent));
    if (modulus_len == 0 || exponent_len == 0) {
        return false;
    }

    return vj_rsa_public_from_raw(key, modulus, modulus_len, exponent, exponent_len);
}

static int vj_mbedtls_rng(void* ctx, unsigned char* buf, size_t len) {
    (void)ctx;
    if (!buf || len == 0) {
        return -1;
    }
    return vj_random_bytes(buf, len) ? 0 : -1;
}

static bool vj_rsa_private_from_pk(VjRSAPrivateKey* key, mbedtls_pk_context* pk) {
    if (!key || !pk || mbedtls_pk_get_type(pk) != MBEDTLS_PK_RSA) {
        return false;
    }

    vj_rsa_private_key_free(key);
    vj_rsa_private_key_init(key);
    vj_mbedtls_init_once();

    mbedtls_rsa_context const* rsa = mbedtls_pk_rsa(*pk);
    if (mbedtls_rsa_copy(&key->rsa, rsa) != 0) {
        vj_rsa_private_key_free(key);
        return false;
    }

    if (mbedtls_rsa_set_padding(&key->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0 ||
        mbedtls_rsa_check_privkey(&key->rsa) != 0) {
        vj_rsa_private_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

void vj_rsa_private_key_init(VjRSAPrivateKey* key) {
    if (!key) {
        return;
    }
    memset(key, 0, sizeof(*key));
    mbedtls_rsa_init(&key->rsa);
}

void vj_rsa_private_key_free(VjRSAPrivateKey* key) {
    if (!key) {
        return;
    }
    mbedtls_rsa_free(&key->rsa);
    memset(key, 0, sizeof(*key));
}

bool vj_rsa_private_from_pkcs8_der(VjRSAPrivateKey* key,
                                   const uint8_t* der, size_t der_len,
                                   const char* password) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_mbedtls_init_once();

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);

    const unsigned char* pwd = nullptr;
    size_t pwd_len = 0;
    if (password) {
        pwd = (const unsigned char*)password;
        pwd_len = strlen(password);
    }

    if (mbedtls_pk_parse_key(&pk, der, der_len, pwd, pwd_len,
                             vj_mbedtls_rng, nullptr) != 0) {
        mbedtls_pk_free(&pk);
        return false;
    }

    bool const ok = vj_rsa_private_from_pk(key, &pk);
    mbedtls_pk_free(&pk);
    return ok;
}

bool vj_rsa_private_from_pem(VjRSAPrivateKey* key, const char* pem, const char* password) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_rsa_private_from_pkcs8_der(key, (const uint8_t*)pem, pem_len + 1, password);
}

bool vj_rsa_public_from_private(const VjRSAPrivateKey* priv, VjRSAPublicKey* pub) {
    if (!priv || !priv->ready || !pub) {
        return false;
    }

    vj_rsa_public_key_free(pub);
    vj_rsa_public_key_init(pub);
    vj_mbedtls_init_once();

    if (mbedtls_rsa_copy(&pub->rsa, &priv->rsa) != 0) {
        vj_rsa_public_key_free(pub);
        return false;
    }

    if (mbedtls_rsa_set_padding(&pub->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0 ||
        mbedtls_rsa_check_pubkey(&pub->rsa) != 0) {
        vj_rsa_public_key_free(pub);
        return false;
    }

    pub->ready = true;
    return true;
}

bool vj_rsa_sign_sha256_pkcs1(const VjRSAPrivateKey* key,
                              const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                              uint8_t* signature, size_t signature_capacity,
                              size_t* signature_len) {
    if (!key || !key->ready || !hash || !signature) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || modulus_bytes > signature_capacity) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_pkcs1_sign(rsa,
                               vj_mbedtls_rng,
                               nullptr,
                               MBEDTLS_MD_SHA256,
                               VJ_SHA256_DIGEST_SIZE,
                               hash,
                               signature) != 0) {
        return false;
    }

    if (signature_len) {
        *signature_len = modulus_bytes;
    }
    return true;
}

bool vj_rsa_sign_rs256(const VjRSAPrivateKey* key,
                       const uint8_t* message, size_t message_len,
                       uint8_t* signature, size_t signature_capacity,
                       size_t* signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(message, message_len, hash);
    return vj_rsa_sign_sha256_pkcs1(key, hash, signature, signature_capacity, signature_len);
}

bool vj_rsa_verify_sha256_pss(const VjRSAPublicKey* key,
                             const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                             const uint8_t* signature, size_t signature_len) {
    if (!key || !key->ready || !hash || !signature) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (signature_len != modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA256) != 0) {
        return false;
    }

    return mbedtls_rsa_rsassa_pss_verify_ext(rsa,
                                           MBEDTLS_MD_SHA256,
                                           VJ_SHA256_DIGEST_SIZE,
                                           hash,
                                           MBEDTLS_MD_SHA256,
                                           MBEDTLS_RSA_SALT_LEN_ANY,
                                           signature) == 0;
}

bool vj_rsa_sign_sha256_pss(const VjRSAPrivateKey* key,
                            const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                            uint8_t* signature, size_t signature_capacity,
                            size_t* signature_len) {
    if (!key || !key->ready || !hash || !signature) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || modulus_bytes > signature_capacity) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA256) != 0) {
        return false;
    }

    if (mbedtls_rsa_rsassa_pss_sign_ext(rsa,
                                        vj_mbedtls_rng,
                                        nullptr,
                                        MBEDTLS_MD_SHA256,
                                        VJ_SHA256_DIGEST_SIZE,
                                        hash,
                                        (int)VJ_SHA256_DIGEST_SIZE,
                                        signature) != 0) {
        return false;
    }

    if (signature_len) {
        *signature_len = modulus_bytes;
    }
    return true;
}

bool vj_rsa_sign_ps256(const VjRSAPrivateKey* key,
                       const uint8_t* message, size_t message_len,
                       uint8_t* signature, size_t signature_capacity,
                       size_t* signature_len) {
    if (!key || !message || !signature) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(message, message_len, hash);
    return vj_rsa_sign_sha256_pss(key, hash, signature, signature_capacity, signature_len);
}

bool vj_rsa_oaep_sha256_encrypt(const VjRSAPublicKey* key,
                                 const uint8_t* label, size_t label_len,
                                 const uint8_t* plaintext, size_t plaintext_len,
                                 uint8_t* ciphertext, size_t ciphertext_capacity) {
    if (!key || !key->ready || !plaintext || !ciphertext) {
        return false;
    }
    if (plaintext_len == 0) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_capacity < modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA256) != 0) {
        return false;
    }

    return mbedtls_rsa_rsaes_oaep_encrypt(rsa,
                                        vj_mbedtls_rng,
                                        nullptr,
                                        label,
                                        label_len,
                                        plaintext_len,
                                        plaintext,
                                        ciphertext) == 0;
}

bool vj_rsa_oaep_sha256_decrypt(const VjRSAPrivateKey* key,
                                 const uint8_t* label, size_t label_len,
                                 const uint8_t* ciphertext, size_t ciphertext_len,
                                 uint8_t* plaintext, size_t plaintext_capacity,
                                 size_t* plaintext_len) {
    if (!key || !key->ready || !ciphertext || !plaintext || !plaintext_len) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_len != modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA256) != 0) {
        return false;
    }

    size_t olen = 0;
    if (mbedtls_rsa_rsaes_oaep_decrypt(rsa,
                                       vj_mbedtls_rng,
                                       nullptr,
                                       label,
                                       label_len,
                                       &olen,
                                       ciphertext,
                                       plaintext,
                                       plaintext_capacity) != 0) {
        return false;
    }

    *plaintext_len = olen;
    return true;
}

bool vj_rsa_oaep_sha1_encrypt(const VjRSAPublicKey* key,
                              const uint8_t* label, size_t label_len,
                              const uint8_t* plaintext, size_t plaintext_len,
                              uint8_t* ciphertext, size_t ciphertext_capacity) {
    if (!key || !key->ready || !plaintext || !ciphertext) {
        return false;
    }
    if (plaintext_len == 0) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_capacity < modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA1) != 0) {
        return false;
    }

    return mbedtls_rsa_rsaes_oaep_encrypt(rsa,
                                        vj_mbedtls_rng,
                                        nullptr,
                                        label,
                                        label_len,
                                        plaintext_len,
                                        plaintext,
                                        ciphertext) == 0;
}

bool vj_rsa_oaep_sha1_decrypt(const VjRSAPrivateKey* key,
                              const uint8_t* label, size_t label_len,
                              const uint8_t* ciphertext, size_t ciphertext_len,
                              uint8_t* plaintext, size_t plaintext_capacity,
                              size_t* plaintext_len) {
    if (!key || !key->ready || !ciphertext || !plaintext || !plaintext_len) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_len != modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V21, MBEDTLS_MD_SHA1) != 0) {
        return false;
    }

    size_t olen = 0;
    if (mbedtls_rsa_rsaes_oaep_decrypt(rsa,
                                       vj_mbedtls_rng,
                                       nullptr,
                                       label,
                                       label_len,
                                       &olen,
                                       ciphertext,
                                       plaintext,
                                       plaintext_capacity) != 0) {
        return false;
    }

    *plaintext_len = olen;
    return true;
}

bool vj_rsa_pkcs1_v15_encrypt(const VjRSAPublicKey* key,
                              const uint8_t* plaintext, size_t plaintext_len,
                              uint8_t* ciphertext, size_t ciphertext_capacity) {
    if (!key || !key->ready || !plaintext || !ciphertext) {
        return false;
    }
    if (plaintext_len == 0) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_capacity < modulus_bytes) {
        return false;
    }
    if (plaintext_len + 11 > modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0) {
        return false;
    }

    return mbedtls_rsa_rsaes_pkcs1_v15_encrypt(rsa,
                                             vj_mbedtls_rng,
                                             nullptr,
                                             plaintext_len,
                                             plaintext,
                                             ciphertext) == 0;
}

bool vj_rsa_pkcs1_v15_decrypt(const VjRSAPrivateKey* key,
                              const uint8_t* ciphertext, size_t ciphertext_len,
                              uint8_t* plaintext, size_t plaintext_capacity,
                              size_t* plaintext_len) {
    if (!key || !key->ready || !ciphertext || !plaintext || !plaintext_len) {
        return false;
    }

    size_t const modulus_bytes = mbedtls_rsa_get_len(&key->rsa);
    if (modulus_bytes == 0 || ciphertext_len != modulus_bytes) {
        return false;
    }

    vj_mbedtls_init_once();
    mbedtls_rsa_context* rsa = (mbedtls_rsa_context*)&key->rsa;
    if (mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE) != 0) {
        return false;
    }

    size_t olen = 0;
    if (mbedtls_rsa_rsaes_pkcs1_v15_decrypt(rsa,
                                            vj_mbedtls_rng,
                                            nullptr,
                                            &olen,
                                            ciphertext,
                                            plaintext,
                                            plaintext_capacity) != 0) {
        return false;
    }

    *plaintext_len = olen;
    return true;
}

static bool vj_es256_pk_is_p256(const mbedtls_pk_context* pk) {
    mbedtls_pk_type_t type;
    const mbedtls_ecp_keypair* ec;

    if (!pk) {
        return false;
    }

    type = mbedtls_pk_get_type(pk);
    if (type != MBEDTLS_PK_ECKEY &&
        type != MBEDTLS_PK_ECKEY_DH &&
        type != MBEDTLS_PK_ECDSA) {
        return false;
    }

    ec = mbedtls_pk_ec(*pk);
    return (ec != nullptr) && mbedtls_ecp_keypair_get_group_id(ec) == MBEDTLS_ECP_DP_SECP256R1;
}

void vj_es256_key_init(VjES256Key* key) {
    if (!key) {
        return;
    }
    memset(key, 0, sizeof(*key));
    mbedtls_pk_init(&key->pk);
}

void vj_es256_key_free(VjES256Key* key) {
    if (!key) {
        return;
    }
    mbedtls_pk_free(&key->pk);
    memset(key, 0, sizeof(*key));
}

bool vj_es256_public_from_spki_der(VjES256Key* key,
                                   const uint8_t* der, size_t der_len) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_es256_key_free(key);
    vj_es256_key_init(key);
    vj_mbedtls_init_once();

    if (mbedtls_pk_parse_public_key(&key->pk, der, der_len) != 0 ||
        !vj_es256_pk_is_p256(&key->pk)) {
        vj_es256_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_es256_public_from_pem(VjES256Key* key, const char* pem) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_es256_public_from_spki_der(key, (const uint8_t*)pem, pem_len + 1);
}

bool vj_es256_private_from_pkcs8_der(VjES256Key* key,
                                     const uint8_t* der, size_t der_len,
                                     const char* password) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_es256_key_free(key);
    vj_es256_key_init(key);
    vj_mbedtls_init_once();

    const unsigned char* pwd = nullptr;
    size_t pwd_len = 0;
    if (password) {
        pwd = (const unsigned char*)password;
        pwd_len = strlen(password);
    }

    if (mbedtls_pk_parse_key(&key->pk, der, der_len, pwd, pwd_len,
                             vj_mbedtls_rng, nullptr) != 0 ||
        !vj_es256_pk_is_p256(&key->pk)) {
        vj_es256_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_es256_private_from_pem(VjES256Key* key, const char* pem, const char* password) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_es256_private_from_pkcs8_der(key, (const uint8_t*)pem, pem_len + 1, password);
}

static bool vj_es256_der_to_raw_p256(const uint8_t* der, size_t der_len,
                                     uint8_t* raw, size_t raw_cap, size_t* raw_len) {
    if (!der || der_len == 0 || !raw || raw_cap < VJ_ES256_SIGNATURE_BYTES) {
        return false;
    }

    const unsigned char* p = der;
    const unsigned char* end = der + der_len;
    size_t seq_len = 0;
    if (mbedtls_asn1_get_tag((unsigned char**)&p, end, &seq_len,
                             MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE) != 0) {
        return false;
    }

    const unsigned char* seq_end = p + seq_len;
    mbedtls_mpi r_mpi;
    mbedtls_mpi s_mpi;
    mbedtls_mpi_init(&r_mpi);
    mbedtls_mpi_init(&s_mpi);

    bool ok = false;
    if (mbedtls_asn1_get_mpi((unsigned char**)&p, seq_end, &r_mpi) == 0 &&
        mbedtls_asn1_get_mpi((unsigned char**)&p, seq_end, &s_mpi) == 0 &&
        p == seq_end &&
        mbedtls_mpi_write_binary(&r_mpi, raw, VJ_ES256_P256_COORD_BYTES) == 0 &&
        mbedtls_mpi_write_binary(&s_mpi, raw + VJ_ES256_P256_COORD_BYTES,
                                 VJ_ES256_P256_COORD_BYTES) == 0) {
        if (raw_len) {
            *raw_len = VJ_ES256_SIGNATURE_BYTES;
        }
        ok = true;
    }

    mbedtls_mpi_free(&r_mpi);
    mbedtls_mpi_free(&s_mpi);
    return ok;
}

static bool vj_es256_raw_to_der_p256(const uint8_t* raw, size_t raw_len,
                                     uint8_t* der, size_t der_cap, size_t* der_len) {
    if (!raw || raw_len != VJ_ES256_SIGNATURE_BYTES || !der || !der_len || der_cap == 0) {
        return false;
    }

    mbedtls_mpi r_mpi;
    mbedtls_mpi s_mpi;
    mbedtls_mpi_init(&r_mpi);
    mbedtls_mpi_init(&s_mpi);

    bool ok = false;
    if (mbedtls_mpi_read_binary(&r_mpi, raw, VJ_ES256_P256_COORD_BYTES) == 0 &&
        mbedtls_mpi_read_binary(&s_mpi, raw + VJ_ES256_P256_COORD_BYTES,
                                VJ_ES256_P256_COORD_BYTES) == 0) {
        unsigned char* p = der + der_cap;
        size_t written = 0;
        int asn_ret;

        asn_ret = mbedtls_asn1_write_mpi(&p, der, &s_mpi);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_mpi(&p, der, &r_mpi);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_len(&p, der, written);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_tag(&p, der,
                                         MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        memmove(der, p, written);
        *der_len = written;
        ok = true;
    }

cleanup:

    mbedtls_mpi_free(&r_mpi);
    mbedtls_mpi_free(&s_mpi);
    return ok;
}

static bool vj_es256_pk_to_ecdsa(const mbedtls_pk_context* pk, mbedtls_ecdsa_context* ecdsa) {
    mbedtls_ecp_keypair const* keypair = mbedtls_pk_ec(*pk);
    if (!keypair) {
        return false;
    }
    return mbedtls_ecdsa_from_keypair(ecdsa, keypair) == 0;
}

bool vj_es256_verify_sha256(const VjES256Key* key,
                            const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                            const uint8_t* signature_raw, size_t signature_raw_len) {
    if (!key || !key->ready || !hash || !signature_raw) {
        return false;
    }
    if (signature_raw_len != VJ_ES256_SIGNATURE_BYTES) {
        return false;
    }

    unsigned char der_sig[VJ_ES256_DER_SIG_MAX];
    size_t der_len = 0;
    if (!vj_es256_raw_to_der_p256(signature_raw, signature_raw_len,
                                  der_sig, sizeof(der_sig), &der_len)) {
        return false;
    }

    mbedtls_ecdsa_context ecdsa;
    mbedtls_ecdsa_init(&ecdsa);
    if (!vj_es256_pk_to_ecdsa(&key->pk, &ecdsa)) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }

    vj_mbedtls_init_once();
    int const ok =
        mbedtls_ecdsa_read_signature(&ecdsa, hash, VJ_SHA256_DIGEST_SIZE, der_sig, der_len);
    mbedtls_ecdsa_free(&ecdsa);
    return ok == 0;
}

bool vj_es256_sign_sha256(const VjES256Key* key,
                          const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                          uint8_t* signature_raw, size_t signature_capacity,
                          size_t* signature_len) {
    if (!key || !key->ready || !hash || !signature_raw) {
        return false;
    }
    if (signature_capacity < VJ_ES256_SIGNATURE_BYTES) {
        return false;
    }

    unsigned char der_sig[VJ_ES256_DER_SIG_MAX];
    size_t der_len = 0;
    mbedtls_ecdsa_context ecdsa;

    mbedtls_ecdsa_init(&ecdsa);
    if (!vj_es256_pk_to_ecdsa(&key->pk, &ecdsa)) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }

    vj_mbedtls_init_once();
    if (mbedtls_ecdsa_write_signature(&ecdsa,
                                      MBEDTLS_MD_SHA256,
                                      hash,
                                      VJ_SHA256_DIGEST_SIZE,
                                      der_sig,
                                      sizeof(der_sig),
                                      &der_len,
                                      vj_mbedtls_rng,
                                      nullptr) != 0) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }
    mbedtls_ecdsa_free(&ecdsa);

    size_t raw_len = 0;
    if (!vj_es256_der_to_raw_p256(der_sig, der_len,
                                  signature_raw, signature_capacity, &raw_len) ||
        raw_len != VJ_ES256_SIGNATURE_BYTES) {
        return false;
    }

    if (signature_len) {
        *signature_len = raw_len;
    }
    return true;
}

bool vj_es256_sign_es256(const VjES256Key* key,
                         const uint8_t* message, size_t message_len,
                         uint8_t* signature_raw, size_t signature_capacity,
                         size_t* signature_len) {
    if (!key || !message || !signature_raw) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(message, message_len, hash);
    return vj_es256_sign_sha256(key, hash, signature_raw, signature_capacity, signature_len);
}

static bool vj_es384_pk_is_p384(const mbedtls_pk_context* pk) {
    mbedtls_pk_type_t type;
    const mbedtls_ecp_keypair* ec;

    if (!pk) {
        return false;
    }

    type = mbedtls_pk_get_type(pk);
    if (type != MBEDTLS_PK_ECKEY &&
        type != MBEDTLS_PK_ECKEY_DH &&
        type != MBEDTLS_PK_ECDSA) {
        return false;
    }

    ec = mbedtls_pk_ec(*pk);
    return (ec != nullptr) && mbedtls_ecp_keypair_get_group_id(ec) == MBEDTLS_ECP_DP_SECP384R1;
}

void vj_es384_key_init(VjES384Key* key) {
    if (!key) {
        return;
    }
    memset(key, 0, sizeof(*key));
    mbedtls_pk_init(&key->pk);
}

void vj_es384_key_free(VjES384Key* key) {
    if (!key) {
        return;
    }
    mbedtls_pk_free(&key->pk);
    memset(key, 0, sizeof(*key));
}

bool vj_es384_public_from_spki_der(VjES384Key* key,
                                   const uint8_t* der, size_t der_len) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_es384_key_free(key);
    vj_es384_key_init(key);
    vj_mbedtls_init_once();

    if (mbedtls_pk_parse_public_key(&key->pk, der, der_len) != 0 ||
        !vj_es384_pk_is_p384(&key->pk)) {
        vj_es384_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_es384_public_from_pem(VjES384Key* key, const char* pem) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_es384_public_from_spki_der(key, (const uint8_t*)pem, pem_len + 1);
}

bool vj_es384_private_from_pkcs8_der(VjES384Key* key,
                                     const uint8_t* der, size_t der_len,
                                     const char* password) {
    if (!key || !der || der_len == 0) {
        return false;
    }

    vj_es384_key_free(key);
    vj_es384_key_init(key);
    vj_mbedtls_init_once();

    const unsigned char* pwd = nullptr;
    size_t pwd_len = 0;
    if (password) {
        pwd = (const unsigned char*)password;
        pwd_len = strlen(password);
    }

    if (mbedtls_pk_parse_key(&key->pk, der, der_len, pwd, pwd_len,
                             vj_mbedtls_rng, nullptr) != 0 ||
        !vj_es384_pk_is_p384(&key->pk)) {
        vj_es384_key_free(key);
        return false;
    }

    key->ready = true;
    return true;
}

bool vj_es384_private_from_pem(VjES384Key* key, const char* pem, const char* password) {
    if (!key || !pem) {
        return false;
    }

    size_t const pem_len = strlen(pem);
    if (pem_len == 0) {
        return false;
    }

    return vj_es384_private_from_pkcs8_der(key, (const uint8_t*)pem, pem_len + 1, password);
}

static bool vj_es384_der_to_raw_p384(const uint8_t* der, size_t der_len,
                                     uint8_t* raw, size_t raw_cap, size_t* raw_len) {
    if (!der || der_len == 0 || !raw || raw_cap < VJ_ES384_SIGNATURE_BYTES) {
        return false;
    }

    const unsigned char* p = der;
    const unsigned char* end = der + der_len;
    size_t seq_len = 0;
    if (mbedtls_asn1_get_tag((unsigned char**)&p, end, &seq_len,
                             MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE) != 0) {
        return false;
    }

    const unsigned char* seq_end = p + seq_len;
    mbedtls_mpi r_mpi;
    mbedtls_mpi s_mpi;
    mbedtls_mpi_init(&r_mpi);
    mbedtls_mpi_init(&s_mpi);

    bool ok = false;
    if (mbedtls_asn1_get_mpi((unsigned char**)&p, seq_end, &r_mpi) == 0 &&
        mbedtls_asn1_get_mpi((unsigned char**)&p, seq_end, &s_mpi) == 0 &&
        p == seq_end &&
        mbedtls_mpi_write_binary(&r_mpi, raw, VJ_ES384_P384_COORD_BYTES) == 0 &&
        mbedtls_mpi_write_binary(&s_mpi, raw + VJ_ES384_P384_COORD_BYTES,
                                 VJ_ES384_P384_COORD_BYTES) == 0) {
        if (raw_len) {
            *raw_len = VJ_ES384_SIGNATURE_BYTES;
        }
        ok = true;
    }

    mbedtls_mpi_free(&r_mpi);
    mbedtls_mpi_free(&s_mpi);
    return ok;
}

static bool vj_es384_raw_to_der_p384(const uint8_t* raw, size_t raw_len,
                                     uint8_t* der, size_t der_cap, size_t* der_len) {
    if (!raw || raw_len != VJ_ES384_SIGNATURE_BYTES || !der || !der_len || der_cap == 0) {
        return false;
    }

    mbedtls_mpi r_mpi;
    mbedtls_mpi s_mpi;
    mbedtls_mpi_init(&r_mpi);
    mbedtls_mpi_init(&s_mpi);

    bool ok = false;
    if (mbedtls_mpi_read_binary(&r_mpi, raw, VJ_ES384_P384_COORD_BYTES) == 0 &&
        mbedtls_mpi_read_binary(&s_mpi, raw + VJ_ES384_P384_COORD_BYTES,
                                VJ_ES384_P384_COORD_BYTES) == 0) {
        unsigned char* p = der + der_cap;
        size_t written = 0;
        int asn_ret;

        asn_ret = mbedtls_asn1_write_mpi(&p, der, &s_mpi);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_mpi(&p, der, &r_mpi);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_len(&p, der, written);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        asn_ret = mbedtls_asn1_write_tag(&p, der,
                                         MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE);
        if (asn_ret < 0) {
            goto cleanup;
        }
        written += (size_t)asn_ret;

        memmove(der, p, written);
        *der_len = written;
        ok = true;
    }

cleanup:
    mbedtls_mpi_free(&r_mpi);
    mbedtls_mpi_free(&s_mpi);
    return ok;
}

static bool vj_es384_pk_to_ecdsa(const mbedtls_pk_context* pk, mbedtls_ecdsa_context* ecdsa) {
    mbedtls_ecp_keypair const* keypair = mbedtls_pk_ec(*pk);
    if (!keypair) {
        return false;
    }
    return mbedtls_ecdsa_from_keypair(ecdsa, keypair) == 0;
}

bool vj_es384_verify_sha384(const VjES384Key* key,
                            const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                            const uint8_t* signature_raw, size_t signature_raw_len) {
    if (!key || !key->ready || !hash || !signature_raw) {
        return false;
    }
    if (signature_raw_len != VJ_ES384_SIGNATURE_BYTES) {
        return false;
    }

    unsigned char der_sig[VJ_ES384_DER_SIG_MAX];
    size_t der_len = 0;
    if (!vj_es384_raw_to_der_p384(signature_raw, signature_raw_len,
                                  der_sig, sizeof(der_sig), &der_len)) {
        return false;
    }

    mbedtls_ecdsa_context ecdsa;
    mbedtls_ecdsa_init(&ecdsa);
    if (!vj_es384_pk_to_ecdsa(&key->pk, &ecdsa)) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }

    vj_mbedtls_init_once();
    int const ok =
        mbedtls_ecdsa_read_signature(&ecdsa, hash, VJ_SHA384_DIGEST_SIZE, der_sig, der_len);
    mbedtls_ecdsa_free(&ecdsa);
    return ok == 0;
}

bool vj_es384_sign_sha384(const VjES384Key* key,
                          const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                          uint8_t* signature_raw, size_t signature_capacity,
                          size_t* signature_len) {
    if (!key || !key->ready || !hash || !signature_raw) {
        return false;
    }
    if (signature_capacity < VJ_ES384_SIGNATURE_BYTES) {
        return false;
    }

    unsigned char der_sig[VJ_ES384_DER_SIG_MAX];
    size_t der_len = 0;
    mbedtls_ecdsa_context ecdsa;

    mbedtls_ecdsa_init(&ecdsa);
    if (!vj_es384_pk_to_ecdsa(&key->pk, &ecdsa)) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }

    vj_mbedtls_init_once();
    if (mbedtls_ecdsa_write_signature(&ecdsa,
                                      MBEDTLS_MD_SHA384,
                                      hash,
                                      VJ_SHA384_DIGEST_SIZE,
                                      der_sig,
                                      sizeof(der_sig),
                                      &der_len,
                                      vj_mbedtls_rng,
                                      nullptr) != 0) {
        mbedtls_ecdsa_free(&ecdsa);
        return false;
    }
    mbedtls_ecdsa_free(&ecdsa);

    size_t raw_len = 0;
    if (!vj_es384_der_to_raw_p384(der_sig, der_len,
                                  signature_raw, signature_capacity, &raw_len) ||
        raw_len != VJ_ES384_SIGNATURE_BYTES) {
        return false;
    }

    if (signature_len) {
        *signature_len = raw_len;
    }
    return true;
}

bool vj_es384_sign_es384(const VjES384Key* key,
                         const uint8_t* message, size_t message_len,
                         uint8_t* signature_raw, size_t signature_capacity,
                         size_t* signature_len) {
    if (!key || !message || !signature_raw) {
        return false;
    }

    uint8_t hash[VJ_SHA384_DIGEST_SIZE];
    vj_sha384(message, message_len, hash);
    return vj_es384_sign_sha384(key, hash, signature_raw, signature_capacity, signature_len);
}

#endif /* VJ_USE_MBEDTLS */

} // namespace vj::crypto::mbedtls

#undef vj_rsa_public_key_init
#undef vj_rsa_public_key_free
#undef vj_rsa_modulus_bytes
#undef vj_rsa_public_from_raw
#undef vj_rsa_verify_sha256_pkcs1
#undef vj_rsa_public_from_spki_der
#undef vj_rsa_public_from_pem
#undef vj_rsa_public_from_jwk_base64url
#undef vj_rsa_private_key_init
#undef vj_rsa_private_key_free
#undef vj_rsa_private_from_pkcs8_der
#undef vj_rsa_private_from_pem
#undef vj_rsa_public_from_private
#undef vj_rsa_sign_sha256_pkcs1
#undef vj_rsa_sign_rs256
#undef vj_rsa_verify_sha256_pss
#undef vj_rsa_sign_sha256_pss
#undef vj_rsa_sign_ps256
#undef vj_rsa_oaep_sha256_encrypt
#undef vj_rsa_oaep_sha256_decrypt
#undef vj_rsa_oaep_sha1_encrypt
#undef vj_rsa_oaep_sha1_decrypt
#undef vj_rsa_pkcs1_v15_encrypt
#undef vj_rsa_pkcs1_v15_decrypt
#undef vj_es256_key_init
#undef vj_es256_key_free
#undef vj_es256_public_from_spki_der
#undef vj_es256_public_from_pem
#undef vj_es256_private_from_pkcs8_der
#undef vj_es256_private_from_pem
#undef vj_es256_verify_sha256
#undef vj_es256_sign_sha256
#undef vj_es256_sign_es256
#undef vj_es384_key_init
#undef vj_es384_key_free
#undef vj_es384_public_from_spki_der
#undef vj_es384_public_from_pem
#undef vj_es384_private_from_pkcs8_der
#undef vj_es384_private_from_pem
#undef vj_es384_verify_sha384
#undef vj_es384_sign_sha384
#undef vj_es384_sign_es384
