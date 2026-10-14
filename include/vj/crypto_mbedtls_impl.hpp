#pragma once

#include "vj/crypto.hpp"

namespace vj::crypto::mbedtls {

void vj_mbedtls_init_once_impl(void);
bool vj_mb_hmac_supported_impl(VjHashAlgorithm algo);
bool vj_mb_hkdf_supported_impl(VjHashAlgorithm algo);
void vj_mb_hmac_init_impl(VjHMACContext* ctx, VjHashAlgorithm algo,
                          const uint8_t* key, size_t key_len);
void vj_mb_hmac_update_impl(VjHMACContext* ctx, const uint8_t* data, size_t len);
void vj_mb_hmac_final_impl(VjHMACContext* ctx, uint8_t* mac);
bool vj_mb_hmac_impl(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
                     const uint8_t* data, size_t data_len, uint8_t* mac);
bool vj_mb_hkdf_extract_impl(VjHashAlgorithm algo, const uint8_t* salt, size_t salt_len,
                             const uint8_t* ikm, size_t ikm_len, uint8_t* prk);
bool vj_mb_hkdf_expand_impl(VjHashAlgorithm algo, const uint8_t* prk, size_t prk_len,
                            const uint8_t* info, size_t info_len, uint8_t* okm,
                            size_t okm_len);
void vj_mb_md5_init_impl(VjMD5Context* ctx);
void vj_mb_md5_update_impl(VjMD5Context* ctx, const uint8_t* data, size_t len);
void vj_mb_md5_final_impl(VjMD5Context* ctx, uint8_t digest[16]);
void vj_mb_md5_impl(const uint8_t* data, size_t len, uint8_t digest[16]);
void vj_mb_sha1_init_impl(VjSHA1Context* ctx);
void vj_mb_sha1_update_impl(VjSHA1Context* ctx, const uint8_t* data, size_t len);
void vj_mb_sha1_final_impl(VjSHA1Context* ctx, uint8_t digest[20]);
void vj_mb_sha1_impl(const uint8_t* data, size_t len, uint8_t digest[20]);
bool vj_mb_pbkdf2_hmac_impl(VjHashAlgorithm algo, const uint8_t* password,
                            size_t password_len, const uint8_t* salt, size_t salt_len,
                            uint32_t iterations, uint8_t* key, size_t key_len);
void vj_mb_sha384_init_impl(VjSHA512Context* ctx);
void vj_mb_sha384_update_impl(VjSHA512Context* ctx, const uint8_t* data, size_t len);
void vj_mb_sha384_final_impl(VjSHA512Context* ctx, uint8_t digest[48]);
void vj_mb_sha384_impl(const uint8_t* data, size_t len, uint8_t digest[48]);
void vj_mb_aes_context_free_impl(VjAESContext* ctx);
bool vj_mb_aes_init_encrypt_impl(VjAESContext* ctx, VjAESKeySize key_size,
                                 const uint8_t* key, VjAESMode mode, const uint8_t* iv);
bool vj_mb_aes_init_decrypt_impl(VjAESContext* ctx, VjAESKeySize key_size,
                                 const uint8_t* key, VjAESMode mode, const uint8_t* iv);
bool vj_mb_aes_encrypt_impl(VjAESContext* ctx, const uint8_t* input,
                            uint8_t* output, size_t len);
bool vj_mb_aes_decrypt_impl(VjAESContext* ctx, const uint8_t* input,
                            uint8_t* output, size_t len);
size_t vj_mb_aes_encrypt_padded_impl(VjAESContext* ctx, const uint8_t* input,
                                     size_t input_len, uint8_t* output,
                                     size_t output_capacity);
size_t vj_mb_aes_decrypt_padded_impl(VjAESContext* ctx, const uint8_t* input,
                                     size_t input_len, uint8_t* output,
                                     size_t output_capacity);

void vj_rsa_public_key_init_impl(VjRSAPublicKey* key);
void vj_rsa_public_key_free_impl(VjRSAPublicKey* key);
size_t vj_rsa_modulus_bytes_impl(const VjRSAPublicKey* key);
bool vj_rsa_public_from_raw_impl(VjRSAPublicKey* key, const uint8_t* modulus,
                                 size_t modulus_len, const uint8_t* exponent,
                                 size_t exponent_len);
bool vj_rsa_verify_sha256_pkcs1_impl(const VjRSAPublicKey* key,
                                     const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                     const uint8_t* signature, size_t signature_len);
bool vj_rsa_public_from_spki_der_impl(VjRSAPublicKey* key, const uint8_t* der, size_t der_len);
bool vj_rsa_public_from_pem_impl(VjRSAPublicKey* key, const char* pem);
bool vj_rsa_public_from_jwk_base64url_impl(VjRSAPublicKey* key, const char* n_b64url,
                                           size_t n_b64url_len, const char* e_b64url,
                                           size_t e_b64url_len);
void vj_rsa_private_key_init_impl(VjRSAPrivateKey* key);
void vj_rsa_private_key_free_impl(VjRSAPrivateKey* key);
bool vj_rsa_private_from_pkcs8_der_impl(VjRSAPrivateKey* key, const uint8_t* der,
                                        size_t der_len, const char* password);
bool vj_rsa_private_from_pem_impl(VjRSAPrivateKey* key, const char* pem, const char* password);
bool vj_rsa_public_from_private_impl(const VjRSAPrivateKey* priv, VjRSAPublicKey* pub);
bool vj_rsa_sign_sha256_pkcs1_impl(const VjRSAPrivateKey* key,
                                   const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                   uint8_t* signature, size_t signature_capacity,
                                   size_t* signature_len);
bool vj_rsa_sign_rs256_impl(const VjRSAPrivateKey* key, const uint8_t* message,
                            size_t message_len, uint8_t* signature,
                            size_t signature_capacity, size_t* signature_len);
bool vj_rsa_verify_sha256_pss_impl(const VjRSAPublicKey* key,
                                   const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                   const uint8_t* signature, size_t signature_len);
bool vj_rsa_sign_sha256_pss_impl(const VjRSAPrivateKey* key,
                                 const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                 uint8_t* signature, size_t signature_capacity,
                                 size_t* signature_len);
bool vj_rsa_sign_ps256_impl(const VjRSAPrivateKey* key, const uint8_t* message,
                            size_t message_len, uint8_t* signature,
                            size_t signature_capacity, size_t* signature_len);
bool vj_rsa_oaep_sha256_encrypt_impl(const VjRSAPublicKey* key, const uint8_t* label,
                                     size_t label_len, const uint8_t* plaintext,
                                     size_t plaintext_len, uint8_t* ciphertext,
                                     size_t ciphertext_capacity);
bool vj_rsa_oaep_sha256_decrypt_impl(const VjRSAPrivateKey* key, const uint8_t* label,
                                     size_t label_len, const uint8_t* ciphertext,
                                     size_t ciphertext_len, uint8_t* plaintext,
                                     size_t plaintext_capacity, size_t* plaintext_len);
bool vj_rsa_oaep_sha1_encrypt_impl(const VjRSAPublicKey* key, const uint8_t* label,
                                   size_t label_len, const uint8_t* plaintext,
                                   size_t plaintext_len, uint8_t* ciphertext,
                                   size_t ciphertext_capacity);
bool vj_rsa_oaep_sha1_decrypt_impl(const VjRSAPrivateKey* key, const uint8_t* label,
                                   size_t label_len, const uint8_t* ciphertext,
                                   size_t ciphertext_len, uint8_t* plaintext,
                                   size_t plaintext_capacity, size_t* plaintext_len);
bool vj_rsa_pkcs1_v15_encrypt_impl(const VjRSAPublicKey* key, const uint8_t* plaintext,
                                   size_t plaintext_len, uint8_t* ciphertext,
                                   size_t ciphertext_capacity);
bool vj_rsa_pkcs1_v15_decrypt_impl(const VjRSAPrivateKey* key, const uint8_t* ciphertext,
                                   size_t ciphertext_len, uint8_t* plaintext,
                                   size_t plaintext_capacity, size_t* plaintext_len);

void vj_es256_key_init_impl(VjES256Key* key);
void vj_es256_key_free_impl(VjES256Key* key);
bool vj_es256_public_from_spki_der_impl(VjES256Key* key, const uint8_t* der, size_t der_len);
bool vj_es256_public_from_pem_impl(VjES256Key* key, const char* pem);
bool vj_es256_private_from_pkcs8_der_impl(VjES256Key* key, const uint8_t* der,
                                          size_t der_len, const char* password);
bool vj_es256_private_from_pem_impl(VjES256Key* key, const char* pem, const char* password);
bool vj_es256_verify_sha256_impl(const VjES256Key* key,
                                 const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                 const uint8_t* signature_raw, size_t signature_raw_len);
bool vj_es256_sign_sha256_impl(const VjES256Key* key,
                               const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                               uint8_t* signature_raw, size_t signature_capacity,
                               size_t* signature_len);
bool vj_es256_sign_es256_impl(const VjES256Key* key, const uint8_t* message,
                              size_t message_len, uint8_t* signature_raw,
                              size_t signature_capacity, size_t* signature_len);
void vj_es384_key_init_impl(VjES384Key* key);
void vj_es384_key_free_impl(VjES384Key* key);
bool vj_es384_public_from_spki_der_impl(VjES384Key* key, const uint8_t* der, size_t der_len);
bool vj_es384_public_from_pem_impl(VjES384Key* key, const char* pem);
bool vj_es384_private_from_pkcs8_der_impl(VjES384Key* key, const uint8_t* der,
                                          size_t der_len, const char* password);
bool vj_es384_private_from_pem_impl(VjES384Key* key, const char* pem, const char* password);
bool vj_es384_verify_sha384_impl(const VjES384Key* key,
                                 const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                                 const uint8_t* signature_raw, size_t signature_raw_len);
bool vj_es384_sign_sha384_impl(const VjES384Key* key,
                               const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                               uint8_t* signature_raw, size_t signature_capacity,
                               size_t* signature_len);
bool vj_es384_sign_es384_impl(const VjES384Key* key, const uint8_t* message,
                              size_t message_len, uint8_t* signature_raw,
                              size_t signature_capacity, size_t* signature_len);

} // namespace vj::crypto::mbedtls
