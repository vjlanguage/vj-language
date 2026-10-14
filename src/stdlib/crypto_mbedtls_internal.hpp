/**
 * @file crypto_mbedtls_internal.hpp
 * @brief mbedTLS helpers for VJ crypto (digests, HMAC, HKDF, PBKDF2).
 */
#ifndef VJ_CRYPTO_MBEDTLS_INTERNAL_H
#define VJ_CRYPTO_MBEDTLS_INTERNAL_H

#ifdef VJ_USE_MBEDTLS

#include "vj/crypto.hpp"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

void vj_mbedtls_init_once(void);

bool vj_mb_hmac_supported(VjHashAlgorithm algo);
bool vj_mb_hkdf_supported(VjHashAlgorithm algo);

void vj_mb_hmac_init(VjHMACContext* ctx, VjHashAlgorithm algo,
                     const uint8_t* key, size_t key_len);
void vj_mb_hmac_update(VjHMACContext* ctx, const uint8_t* data, size_t len);
void vj_mb_hmac_final(VjHMACContext* ctx, uint8_t* mac);
bool vj_mb_hmac(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                const uint8_t* data, size_t data_len, uint8_t* mac);

bool vj_mb_hkdf_extract(VjHashAlgorithm algo,
                        const uint8_t* salt, size_t salt_len,
                        const uint8_t* ikm, size_t ikm_len,
                        uint8_t* prk);
bool vj_mb_hkdf_expand(VjHashAlgorithm algo,
                         const uint8_t* prk, size_t prk_len,
                         const uint8_t* info, size_t info_len,
                         uint8_t* okm, size_t okm_len);

void vj_mb_md5_init(VjMD5Context* ctx);
void vj_mb_md5_update(VjMD5Context* ctx, const uint8_t* data, size_t len);
void vj_mb_md5_final(VjMD5Context* ctx, uint8_t digest[16]);
void vj_mb_md5(const uint8_t* data, size_t len, uint8_t digest[16]);

void vj_mb_sha1_init(VjSHA1Context* ctx);
void vj_mb_sha1_update(VjSHA1Context* ctx, const uint8_t* data, size_t len);
void vj_mb_sha1_final(VjSHA1Context* ctx, uint8_t digest[20]);
void vj_mb_sha1(const uint8_t* data, size_t len, uint8_t digest[20]);

void vj_mb_sha384_init(VjSHA512Context* ctx);
void vj_mb_sha384_update(VjSHA512Context* ctx, const uint8_t* data, size_t len);
void vj_mb_sha384_final(VjSHA512Context* ctx, uint8_t digest[48]);
void vj_mb_sha384(const uint8_t* data, size_t len, uint8_t digest[48]);

bool vj_mb_pbkdf2_hmac(VjHashAlgorithm algo,
                       const uint8_t* password, size_t password_len,
                       const uint8_t* salt, size_t salt_len, uint32_t iterations,
                       uint8_t* key, size_t key_len);

bool vj_mb_aes_init_encrypt(VjAESContext* ctx, VjAESKeySize key_size,
                            const uint8_t* key, VjAESMode mode, const uint8_t* iv);
bool vj_mb_aes_init_decrypt(VjAESContext* ctx, VjAESKeySize key_size,
                            const uint8_t* key, VjAESMode mode, const uint8_t* iv);
bool vj_mb_aes_encrypt(VjAESContext* ctx, const uint8_t* input,
                       uint8_t* output, size_t len);
bool vj_mb_aes_decrypt(VjAESContext* ctx, const uint8_t* input,
                       uint8_t* output, size_t len);
size_t vj_mb_aes_encrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                                uint8_t* output, size_t output_capacity);
size_t vj_mb_aes_decrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                                uint8_t* output, size_t output_capacity);
void vj_mb_aes_context_free(VjAESContext* ctx);


#endif /* VJ_USE_MBEDTLS */

#endif /* VJ_CRYPTO_MBEDTLS_INTERNAL_H */
