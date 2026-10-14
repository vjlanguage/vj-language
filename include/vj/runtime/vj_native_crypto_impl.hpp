#pragma once
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* crypto_sha256_hex_impl(const VjNativeString* data);
VjNativeString* crypto_bcrypt_hash_impl(const VjNativeString* password, int64_t work_factor);
int64_t crypto_bcrypt_verify_impl(const VjNativeString* password, const VjNativeString* hash);
VjNativeString* crypto_ed25519_keypair_impl(void);
VjNativeString* crypto_jwt_sign_eddsa_impl(const VjNativeString* sk_hex, const VjNativeString* payload, const VjNativeString* header_json);
VjNativeString* crypto_jwt_header_kid_impl(const VjNativeString* jwt);
VjNativeString* crypto_jwt_payload_json_impl(const VjNativeString* jwt);
int64_t crypto_jwt_verify_eddsa_impl(const VjNativeString* pk_hex, const VjNativeString* jwt);
int64_t crypto_jwt_validate_eddsa_impl(const VjNativeString* pk_hex, const VjNativeString* jwt, int64_t now_unix, const VjNativeString* expected_iss, const VjNativeString* expected_aud, int64_t leeway_sec, int64_t require_exp);
int64_t crypto_jwt_verify_hs256_impl(const VjNativeString* secret, const VjNativeString* jwt);
int64_t crypto_jwt_verify_hs384_impl(const VjNativeString* secret, const VjNativeString* jwt);
int64_t crypto_jwt_verify_hs512_impl(const VjNativeString* secret, const VjNativeString* jwt);
int64_t crypto_jwt_verify_rs256_impl(const VjNativeString* pem, const VjNativeString* jwt);
VjNativeString* crypto_jwt_sign_rs256_impl(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* payload, const VjNativeString* header_json);
VjNativeString* crypto_rsa_oaep_encrypt_impl(const VjNativeString* pem, const VjNativeString* plaintext, const VjNativeString* label);
VjNativeString* crypto_rsa_oaep_decrypt_impl(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64, const VjNativeString* label);
VjNativeString* crypto_rsa_oaep_sha1_encrypt_impl(const VjNativeString* pem, const VjNativeString* plaintext, const VjNativeString* label);
VjNativeString* crypto_rsa_oaep_sha1_decrypt_impl(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64, const VjNativeString* label);
VjNativeString* crypto_rsa_pkcs1_encrypt_impl(const VjNativeString* pem, const VjNativeString* plaintext);
VjNativeString* crypto_rsa_pkcs1_decrypt_impl(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64);
VjNativeString* crypto_nanoid_impl(void);
VjNativeString* crypto_uuid_impl(void);

}  // namespace vj::runtime
