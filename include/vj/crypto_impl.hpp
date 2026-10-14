#pragma once

#include "vj/crypto.hpp"

namespace vj::crypto {

size_t vj_hash_digest_size_impl(VjHashAlgorithm algo);
size_t vj_hash_block_size_impl(VjHashAlgorithm algo);
bool vj_hash_impl(VjHashAlgorithm algo, const uint8_t* data, size_t len, uint8_t* digest);
bool vj_hash_string_impl(VjHashAlgorithm algo, const char* str, uint8_t* digest);
void vj_hmac_init_impl(VjHMACContext* ctx, VjHashAlgorithm algo, const uint8_t* key,
                       size_t key_len);
void vj_hmac_update_impl(VjHMACContext* ctx, const uint8_t* data, size_t len);
void vj_hmac_final_impl(VjHMACContext* ctx, uint8_t* mac);
bool vj_hmac_impl(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                  const uint8_t* data, size_t data_len, uint8_t* mac);

VjCryptoRandom* vj_crypto_random_create_impl(void);
void vj_crypto_random_free_impl(VjCryptoRandom* rng);
bool vj_crypto_random_bytes_impl(VjCryptoRandom* rng, uint8_t* buffer, size_t len);
bool vj_random_bytes_impl(uint8_t* buffer, size_t len);
uint32_t vj_random_uint32_impl(void);
uint64_t vj_random_uint64_impl(void);
uint32_t vj_random_range_impl(uint32_t max);

size_t vj_base64_encode_len_impl(size_t input_len);
size_t vj_base64_decode_len_impl(const char* input, size_t input_len);
char* vj_base64_encode_impl(const uint8_t* data, size_t len, char* output, size_t output_size);
size_t vj_base64_decode_impl(const char* input, size_t input_len, uint8_t* output,
                             size_t output_size);
char* vj_base64_encode_alloc_impl(const uint8_t* data, size_t len);
uint8_t* vj_base64_decode_alloc_impl(const char* input, size_t* output_len);
size_t vj_base64url_decode_len_impl(const char* input, size_t input_len);
size_t vj_base64url_decode_impl(const char* input, size_t input_len, uint8_t* output,
                                size_t output_size);
size_t vj_base64url_encode_len_impl(size_t input_len);
size_t vj_base64url_encode_impl(const uint8_t* data, size_t len, char* output,
                                size_t output_size);
char* vj_hex_encode_impl(const uint8_t* data, size_t len, char* output, size_t output_size);
size_t vj_hex_decode_impl(const char* input, size_t input_len, uint8_t* output,
                          size_t output_size);
char* vj_hex_encode_alloc_impl(const uint8_t* data, size_t len);
uint8_t* vj_hex_decode_alloc_impl(const char* input, size_t* output_len);

bool vj_pbkdf2_impl(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                    const uint8_t* salt, size_t salt_len, uint32_t iterations,
                    uint8_t* key, size_t key_len);
bool vj_pbkdf2_hmac_impl(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                         const uint8_t* salt, size_t salt_len, uint32_t iterations,
                         uint8_t* key, size_t key_len);

#ifdef VJ_USE_MBEDTLS
bool vj_rsa_verify_rs256_impl(const VjRSAPublicKey* key, const uint8_t* message,
                              size_t message_len, const uint8_t* signature,
                              size_t signature_len);
bool vj_rsa_verify_ps256_impl(const VjRSAPublicKey* key, const uint8_t* message,
                              size_t message_len, const uint8_t* signature,
                              size_t signature_len);
#endif

bool vj_crypto_compare_impl(const uint8_t* a, const uint8_t* b, size_t len);
bool vj_crypto_is_zero_impl(const uint8_t* data, size_t len);
bool vj_hkdf_extract_impl(VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
                          const uint8_t* ikm, size_t ikm_len, uint8_t* prk);
bool vj_hkdf_expand_impl(VjHashAlgorithm algo, const uint8_t* prk, size_t prk_len,
                         const uint8_t* info, size_t info_len, uint8_t* okm, size_t okm_len);
bool vj_hkdf_impl(VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
                  const uint8_t* ikm, size_t ikm_len, const uint8_t* info, size_t info_len,
                  uint8_t* okm, size_t okm_len);
bool vj_create_hmac_signature_impl(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                                   const uint8_t* message, size_t message_len,
                                   uint8_t* signature, size_t signature_len);
bool vj_verify_hmac_signature_impl(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                                   const uint8_t* message, size_t message_len,
                                   const uint8_t* signature, size_t signature_len);
void vj_secure_zero_impl(void* ptr, size_t len);
void* vj_secure_alloc_impl(size_t size);
void vj_secure_free_impl(void* ptr, size_t size);

} // namespace vj::crypto
