#include "vj/crypto_impl.hpp"

#define VJ_CRYPTO_FACADE(ret, name, params, args) \
    ret name params { return vj::crypto::name##_impl args; }
#define VJ_CRYPTO_VOID_FACADE(name, params, args) \
    void name params { vj::crypto::name##_impl args; }

VJ_CRYPTO_FACADE(size_t, vj_hash_digest_size, (VjHashAlgorithm algo), (algo))
VJ_CRYPTO_FACADE(size_t, vj_hash_block_size, (VjHashAlgorithm algo), (algo))
VJ_CRYPTO_FACADE(bool, vj_hash,
                 (VjHashAlgorithm algo, const uint8_t* data, size_t len, uint8_t* digest),
                 (algo, data, len, digest))
VJ_CRYPTO_FACADE(bool, vj_hash_string,
                 (VjHashAlgorithm algo, const char* str, uint8_t* digest), (algo, str, digest))
VJ_CRYPTO_VOID_FACADE(vj_hmac_init,
                      (VjHMACContext* ctx, VjHashAlgorithm algo, const uint8_t* key,
                       size_t key_len), (ctx, algo, key, key_len))
VJ_CRYPTO_VOID_FACADE(vj_hmac_update,
                      (VjHMACContext* ctx, const uint8_t* data, size_t len), (ctx, data, len))
VJ_CRYPTO_VOID_FACADE(vj_hmac_final, (VjHMACContext* ctx, uint8_t* mac), (ctx, mac))
VJ_CRYPTO_FACADE(bool, vj_hmac,
                 (VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                  const uint8_t* data, size_t data_len, uint8_t* mac),
                 (algo, key, key_len, data, data_len, mac))

VJ_CRYPTO_FACADE(VjCryptoRandom*, vj_crypto_random_create, (void), ())
VJ_CRYPTO_VOID_FACADE(vj_crypto_random_free, (VjCryptoRandom* rng), (rng))
VJ_CRYPTO_FACADE(bool, vj_crypto_random_bytes,
                 (VjCryptoRandom* rng, uint8_t* buffer, size_t len), (rng, buffer, len))
VJ_CRYPTO_FACADE(bool, vj_random_bytes, (uint8_t* buffer, size_t len), (buffer, len))
VJ_CRYPTO_FACADE(uint32_t, vj_random_uint32, (void), ())
VJ_CRYPTO_FACADE(uint64_t, vj_random_uint64, (void), ())
VJ_CRYPTO_FACADE(uint32_t, vj_random_range, (uint32_t max), (max))

VJ_CRYPTO_FACADE(size_t, vj_base64_encode_len, (size_t input_len), (input_len))
VJ_CRYPTO_FACADE(size_t, vj_base64_decode_len,
                 (const char* input, size_t input_len), (input, input_len))
VJ_CRYPTO_FACADE(char*, vj_base64_encode,
                 (const uint8_t* data, size_t len, char* output, size_t output_size),
                 (data, len, output, output_size))
VJ_CRYPTO_FACADE(size_t, vj_base64_decode,
                 (const char* input, size_t input_len, uint8_t* output, size_t output_size),
                 (input, input_len, output, output_size))
VJ_CRYPTO_FACADE(char*, vj_base64_encode_alloc,
                 (const uint8_t* data, size_t len), (data, len))
VJ_CRYPTO_FACADE(uint8_t*, vj_base64_decode_alloc,
                 (const char* input, size_t* output_len), (input, output_len))
VJ_CRYPTO_FACADE(size_t, vj_base64url_decode_len,
                 (const char* input, size_t input_len), (input, input_len))
VJ_CRYPTO_FACADE(size_t, vj_base64url_decode,
                 (const char* input, size_t input_len, uint8_t* output, size_t output_size),
                 (input, input_len, output, output_size))
VJ_CRYPTO_FACADE(size_t, vj_base64url_encode_len, (size_t input_len), (input_len))
VJ_CRYPTO_FACADE(size_t, vj_base64url_encode,
                 (const uint8_t* data, size_t len, char* output, size_t output_size),
                 (data, len, output, output_size))
VJ_CRYPTO_FACADE(char*, vj_hex_encode,
                 (const uint8_t* data, size_t len, char* output, size_t output_size),
                 (data, len, output, output_size))
VJ_CRYPTO_FACADE(size_t, vj_hex_decode,
                 (const char* input, size_t input_len, uint8_t* output, size_t output_size),
                 (input, input_len, output, output_size))
VJ_CRYPTO_FACADE(char*, vj_hex_encode_alloc,
                 (const uint8_t* data, size_t len), (data, len))
VJ_CRYPTO_FACADE(uint8_t*, vj_hex_decode_alloc,
                 (const char* input, size_t* output_len), (input, output_len))

VJ_CRYPTO_FACADE(bool, vj_pbkdf2,
                 (VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                  const uint8_t* salt, size_t salt_len, uint32_t iterations,
                  uint8_t* key, size_t key_len),
                 (algo, password, password_len, salt, salt_len, iterations, key, key_len))
VJ_CRYPTO_FACADE(bool, vj_pbkdf2_hmac,
                 (VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                  const uint8_t* salt, size_t salt_len, uint32_t iterations,
                  uint8_t* key, size_t key_len),
                 (algo, password, password_len, salt, salt_len, iterations, key, key_len))

#ifdef VJ_USE_MBEDTLS
VJ_CRYPTO_FACADE(bool, vj_rsa_verify_rs256,
                 (const VjRSAPublicKey* key, const uint8_t* message, size_t message_len,
                  const uint8_t* signature, size_t signature_len),
                 (key, message, message_len, signature, signature_len))
VJ_CRYPTO_FACADE(bool, vj_rsa_verify_ps256,
                 (const VjRSAPublicKey* key, const uint8_t* message, size_t message_len,
                  const uint8_t* signature, size_t signature_len),
                 (key, message, message_len, signature, signature_len))
#endif

VJ_CRYPTO_FACADE(bool, vj_crypto_compare,
                 (const uint8_t* a, const uint8_t* b, size_t len), (a, b, len))
VJ_CRYPTO_FACADE(bool, vj_crypto_is_zero, (const uint8_t* data, size_t len), (data, len))
VJ_CRYPTO_FACADE(bool, vj_hkdf_extract,
                 (VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
                  const uint8_t* ikm, size_t ikm_len, uint8_t* prk),
                 (algo, salt, salt_len, ikm, ikm_len, prk))
VJ_CRYPTO_FACADE(bool, vj_hkdf_expand,
                 (VjHashAlgorithm algo, const uint8_t* prk, size_t prk_len,
                  const uint8_t* info, size_t info_len, uint8_t* okm, size_t okm_len),
                 (algo, prk, prk_len, info, info_len, okm, okm_len))
VJ_CRYPTO_FACADE(bool, vj_hkdf,
                 (VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
                  const uint8_t* ikm, size_t ikm_len, const uint8_t* info, size_t info_len,
                  uint8_t* okm, size_t okm_len),
                 (algo, salt, salt_len, ikm, ikm_len, info, info_len, okm, okm_len))
VJ_CRYPTO_FACADE(bool, vj_create_hmac_signature,
                 (VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                  const uint8_t* message, size_t message_len, uint8_t* signature,
                  size_t signature_len),
                 (algo, key, key_len, message, message_len, signature, signature_len))
VJ_CRYPTO_FACADE(bool, vj_verify_hmac_signature,
                 (VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                  const uint8_t* message, size_t message_len, const uint8_t* signature,
                  size_t signature_len),
                 (algo, key, key_len, message, message_len, signature, signature_len))
VJ_CRYPTO_VOID_FACADE(vj_secure_zero, (void* ptr, size_t len), (ptr, len))
VJ_CRYPTO_FACADE(void*, vj_secure_alloc, (size_t size), (size))
VJ_CRYPTO_VOID_FACADE(vj_secure_free, (void* ptr, size_t size), (ptr, size))

#undef VJ_CRYPTO_FACADE
#undef VJ_CRYPTO_VOID_FACADE
