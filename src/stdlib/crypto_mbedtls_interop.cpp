#include "vj/crypto_mbedtls_impl.hpp"

#define VJ_MB_FACADE(ret, name, params, args) \
    ret name params { return vj::crypto::mbedtls::name##_impl args; }
#define VJ_MB_VOID_FACADE(name, params, args) \
    void name params { vj::crypto::mbedtls::name##_impl args; }

VJ_MB_VOID_FACADE(vj_mbedtls_init_once, (void), ())
VJ_MB_FACADE(bool, vj_mb_hmac_supported, (VjHashAlgorithm algo), (algo))
VJ_MB_FACADE(bool, vj_mb_hkdf_supported, (VjHashAlgorithm algo), (algo))
VJ_MB_VOID_FACADE(vj_mb_hmac_init,
                  (VjHMACContext* ctx, VjHashAlgorithm algo, const uint8_t* key,
                   size_t key_len), (ctx, algo, key, key_len))
VJ_MB_VOID_FACADE(vj_mb_hmac_update,
                  (VjHMACContext* ctx, const uint8_t* data, size_t len), (ctx, data, len))
VJ_MB_VOID_FACADE(vj_mb_hmac_final, (VjHMACContext* ctx, uint8_t* mac), (ctx, mac))
VJ_MB_FACADE(bool, vj_mb_hmac,
             (VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
              const uint8_t* data, size_t data_len, uint8_t* mac),
             (algo, key, key_len, data, data_len, mac))
VJ_MB_FACADE(bool, vj_mb_hkdf_extract,
             (VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
              const uint8_t* ikm, size_t ikm_len, uint8_t* prk),
             (algo, salt, salt_len, ikm, ikm_len, prk))
VJ_MB_FACADE(bool, vj_mb_hkdf_expand,
             (VjHashAlgorithm algo, const uint8_t* prk, size_t prk_len,
              const uint8_t* info, size_t info_len, uint8_t* okm, size_t okm_len),
             (algo, prk, prk_len, info, info_len, okm, okm_len))
VJ_MB_VOID_FACADE(vj_mb_md5_init, (VjMD5Context* ctx), (ctx))
VJ_MB_VOID_FACADE(vj_mb_md5_update,
                  (VjMD5Context* ctx, const uint8_t* data, size_t len), (ctx, data, len))
VJ_MB_VOID_FACADE(vj_mb_md5_final, (VjMD5Context* ctx, uint8_t digest[16]), (ctx, digest))
VJ_MB_VOID_FACADE(vj_mb_md5,
                  (const uint8_t* data, size_t len, uint8_t digest[16]), (data, len, digest))
VJ_MB_VOID_FACADE(vj_mb_sha1_init, (VjSHA1Context* ctx), (ctx))
VJ_MB_VOID_FACADE(vj_mb_sha1_update,
                  (VjSHA1Context* ctx, const uint8_t* data, size_t len), (ctx, data, len))
VJ_MB_VOID_FACADE(vj_mb_sha1_final, (VjSHA1Context* ctx, uint8_t digest[20]), (ctx, digest))
VJ_MB_VOID_FACADE(vj_mb_sha1,
                  (const uint8_t* data, size_t len, uint8_t digest[20]), (data, len, digest))
VJ_MB_FACADE(bool, vj_mb_pbkdf2_hmac,
             (VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
              const uint8_t* salt, size_t salt_len, uint32_t iterations,
              uint8_t* key, size_t key_len),
             (algo, password, password_len, salt, salt_len, iterations, key, key_len))
VJ_MB_VOID_FACADE(vj_mb_sha384_init, (VjSHA512Context* ctx), (ctx))
VJ_MB_VOID_FACADE(vj_mb_sha384_update,
                  (VjSHA512Context* ctx, const uint8_t* data, size_t len), (ctx, data, len))
VJ_MB_VOID_FACADE(vj_mb_sha384_final,
                  (VjSHA512Context* ctx, uint8_t digest[48]), (ctx, digest))
VJ_MB_VOID_FACADE(vj_mb_sha384,
                  (const uint8_t* data, size_t len, uint8_t digest[48]), (data, len, digest))
VJ_MB_VOID_FACADE(vj_mb_aes_context_free, (VjAESContext* ctx), (ctx))
VJ_MB_FACADE(bool, vj_mb_aes_init_encrypt,
             (VjAESContext* ctx, VjAESKeySize key_size, const uint8_t* key,
              VjAESMode mode, const uint8_t* iv), (ctx, key_size, key, mode, iv))
VJ_MB_FACADE(bool, vj_mb_aes_init_decrypt,
             (VjAESContext* ctx, VjAESKeySize key_size, const uint8_t* key,
              VjAESMode mode, const uint8_t* iv), (ctx, key_size, key, mode, iv))
VJ_MB_FACADE(bool, vj_mb_aes_encrypt,
             (VjAESContext* ctx, const uint8_t* input, uint8_t* output, size_t len),
             (ctx, input, output, len))
VJ_MB_FACADE(bool, vj_mb_aes_decrypt,
             (VjAESContext* ctx, const uint8_t* input, uint8_t* output, size_t len),
             (ctx, input, output, len))
VJ_MB_FACADE(size_t, vj_mb_aes_encrypt_padded,
             (VjAESContext* ctx, const uint8_t* input, size_t input_len,
              uint8_t* output, size_t output_capacity),
             (ctx, input, input_len, output, output_capacity))
VJ_MB_FACADE(size_t, vj_mb_aes_decrypt_padded,
             (VjAESContext* ctx, const uint8_t* input, size_t input_len,
              uint8_t* output, size_t output_capacity),
             (ctx, input, input_len, output, output_capacity))

VJ_MB_VOID_FACADE(vj_rsa_public_key_init, (VjRSAPublicKey* key), (key))
VJ_MB_VOID_FACADE(vj_rsa_public_key_free, (VjRSAPublicKey* key), (key))
VJ_MB_FACADE(size_t, vj_rsa_modulus_bytes, (const VjRSAPublicKey* key), (key))
VJ_MB_FACADE(bool, vj_rsa_public_from_raw,
             (VjRSAPublicKey* key, const uint8_t* modulus, size_t modulus_len,
              const uint8_t* exponent, size_t exponent_len),
             (key, modulus, modulus_len, exponent, exponent_len))
VJ_MB_FACADE(bool, vj_rsa_verify_sha256_pkcs1,
             (const VjRSAPublicKey* key, const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
              const uint8_t* signature, size_t signature_len),
             (key, hash, signature, signature_len))
VJ_MB_FACADE(bool, vj_rsa_public_from_spki_der,
             (VjRSAPublicKey* key, const uint8_t* der, size_t der_len), (key, der, der_len))
VJ_MB_FACADE(bool, vj_rsa_public_from_pem,
             (VjRSAPublicKey* key, const char* pem), (key, pem))
VJ_MB_FACADE(bool, vj_rsa_public_from_jwk_base64url,
             (VjRSAPublicKey* key, const char* n_b64url, size_t n_b64url_len,
              const char* e_b64url, size_t e_b64url_len),
             (key, n_b64url, n_b64url_len, e_b64url, e_b64url_len))
VJ_MB_VOID_FACADE(vj_rsa_private_key_init, (VjRSAPrivateKey* key), (key))
VJ_MB_VOID_FACADE(vj_rsa_private_key_free, (VjRSAPrivateKey* key), (key))
VJ_MB_FACADE(bool, vj_rsa_private_from_pkcs8_der,
             (VjRSAPrivateKey* key, const uint8_t* der, size_t der_len, const char* password),
             (key, der, der_len, password))
VJ_MB_FACADE(bool, vj_rsa_private_from_pem,
             (VjRSAPrivateKey* key, const char* pem, const char* password), (key, pem, password))
VJ_MB_FACADE(bool, vj_rsa_public_from_private,
             (const VjRSAPrivateKey* priv, VjRSAPublicKey* pub), (priv, pub))
VJ_MB_FACADE(bool, vj_rsa_sign_sha256_pkcs1,
             (const VjRSAPrivateKey* key, const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
              uint8_t* signature, size_t signature_capacity, size_t* signature_len),
             (key, hash, signature, signature_capacity, signature_len))
VJ_MB_FACADE(bool, vj_rsa_sign_rs256,
             (const VjRSAPrivateKey* key, const uint8_t* message, size_t message_len,
              uint8_t* signature, size_t signature_capacity, size_t* signature_len),
             (key, message, message_len, signature, signature_capacity, signature_len))
VJ_MB_FACADE(bool, vj_rsa_verify_sha256_pss,
             (const VjRSAPublicKey* key, const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
              const uint8_t* signature, size_t signature_len),
             (key, hash, signature, signature_len))
VJ_MB_FACADE(bool, vj_rsa_sign_sha256_pss,
             (const VjRSAPrivateKey* key, const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
              uint8_t* signature, size_t signature_capacity, size_t* signature_len),
             (key, hash, signature, signature_capacity, signature_len))
VJ_MB_FACADE(bool, vj_rsa_sign_ps256,
             (const VjRSAPrivateKey* key, const uint8_t* message, size_t message_len,
              uint8_t* signature, size_t signature_capacity, size_t* signature_len),
             (key, message, message_len, signature, signature_capacity, signature_len))
VJ_MB_FACADE(bool, vj_rsa_oaep_sha256_encrypt,
             (const VjRSAPublicKey* key, const uint8_t* label, size_t label_len,
              const uint8_t* plaintext, size_t plaintext_len, uint8_t* ciphertext,
              size_t ciphertext_capacity),
             (key, label, label_len, plaintext, plaintext_len, ciphertext, ciphertext_capacity))
VJ_MB_FACADE(bool, vj_rsa_oaep_sha256_decrypt,
             (const VjRSAPrivateKey* key, const uint8_t* label, size_t label_len,
              const uint8_t* ciphertext, size_t ciphertext_len, uint8_t* plaintext,
              size_t plaintext_capacity, size_t* plaintext_len),
             (key, label, label_len, ciphertext, ciphertext_len, plaintext,
              plaintext_capacity, plaintext_len))
VJ_MB_FACADE(bool, vj_rsa_oaep_sha1_encrypt,
             (const VjRSAPublicKey* key, const uint8_t* label, size_t label_len,
              const uint8_t* plaintext, size_t plaintext_len, uint8_t* ciphertext,
              size_t ciphertext_capacity),
             (key, label, label_len, plaintext, plaintext_len, ciphertext, ciphertext_capacity))
VJ_MB_FACADE(bool, vj_rsa_oaep_sha1_decrypt,
             (const VjRSAPrivateKey* key, const uint8_t* label, size_t label_len,
              const uint8_t* ciphertext, size_t ciphertext_len, uint8_t* plaintext,
              size_t plaintext_capacity, size_t* plaintext_len),
             (key, label, label_len, ciphertext, ciphertext_len, plaintext,
              plaintext_capacity, plaintext_len))
VJ_MB_FACADE(bool, vj_rsa_pkcs1_v15_encrypt,
             (const VjRSAPublicKey* key, const uint8_t* plaintext, size_t plaintext_len,
              uint8_t* ciphertext, size_t ciphertext_capacity),
             (key, plaintext, plaintext_len, ciphertext, ciphertext_capacity))
VJ_MB_FACADE(bool, vj_rsa_pkcs1_v15_decrypt,
             (const VjRSAPrivateKey* key, const uint8_t* ciphertext, size_t ciphertext_len,
              uint8_t* plaintext, size_t plaintext_capacity, size_t* plaintext_len),
             (key, ciphertext, ciphertext_len, plaintext, plaintext_capacity, plaintext_len))

#define VJ_MB_EC_FACADE(bits, hashbits) \
    VJ_MB_VOID_FACADE(vj_es##bits##_key_init, (VjES##bits##Key* key), (key)) \
    VJ_MB_VOID_FACADE(vj_es##bits##_key_free, (VjES##bits##Key* key), (key)) \
    VJ_MB_FACADE(bool, vj_es##bits##_public_from_spki_der, \
                 (VjES##bits##Key* key, const uint8_t* der, size_t der_len), (key, der, der_len)) \
    VJ_MB_FACADE(bool, vj_es##bits##_public_from_pem, \
                 (VjES##bits##Key* key, const char* pem), (key, pem)) \
    VJ_MB_FACADE(bool, vj_es##bits##_private_from_pkcs8_der, \
                 (VjES##bits##Key* key, const uint8_t* der, size_t der_len, const char* password), \
                 (key, der, der_len, password)) \
    VJ_MB_FACADE(bool, vj_es##bits##_private_from_pem, \
                 (VjES##bits##Key* key, const char* pem, const char* password), (key, pem, password)) \
    VJ_MB_FACADE(bool, vj_es##bits##_verify_sha##hashbits, \
                 (const VjES##bits##Key* key, const uint8_t hash[VJ_SHA##hashbits##_DIGEST_SIZE], \
                  const uint8_t* signature_raw, size_t signature_raw_len), \
                 (key, hash, signature_raw, signature_raw_len)) \
    VJ_MB_FACADE(bool, vj_es##bits##_sign_sha##hashbits, \
                 (const VjES##bits##Key* key, const uint8_t hash[VJ_SHA##hashbits##_DIGEST_SIZE], \
                  uint8_t* signature_raw, size_t signature_capacity, size_t* signature_len), \
                 (key, hash, signature_raw, signature_capacity, signature_len)) \
    VJ_MB_FACADE(bool, vj_es##bits##_sign_es##bits, \
                 (const VjES##bits##Key* key, const uint8_t* message, size_t message_len, \
                  uint8_t* signature_raw, size_t signature_capacity, size_t* signature_len), \
                 (key, message, message_len, signature_raw, signature_capacity, signature_len))

VJ_MB_EC_FACADE(256, 256)
VJ_MB_EC_FACADE(384, 384)
#undef VJ_MB_EC_FACADE

#undef VJ_MB_FACADE
#undef VJ_MB_VOID_FACADE
