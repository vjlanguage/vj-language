/** @file vj_native_crypto_interop.cpp */
#include "vj/runtime/vj_native_crypto_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_crypto_sha256_hex(const VjNativeString* data) {
    return vj::runtime::crypto_sha256_hex_impl(data);
}

VjNativeString* vj_crypto_bcrypt_hash(const VjNativeString* password, int64_t work_factor) {
    return vj::runtime::crypto_bcrypt_hash_impl(password, work_factor);
}

int64_t vj_crypto_bcrypt_verify(const VjNativeString* password, const VjNativeString* hash) {
    return vj::runtime::crypto_bcrypt_verify_impl(password, hash);
}

VjNativeString* vj_crypto_ed25519_keypair(void) {
    return vj::runtime::crypto_ed25519_keypair_impl();
}

VjNativeString* vj_crypto_jwt_sign_eddsa(const VjNativeString* sk_hex, const VjNativeString* payload, const VjNativeString* header_json) {
    return vj::runtime::crypto_jwt_sign_eddsa_impl(sk_hex, payload, header_json);
}

VjNativeString* vj_crypto_jwt_header_kid(const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_header_kid_impl(jwt);
}

VjNativeString* vj_crypto_jwt_payload_json(const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_payload_json_impl(jwt);
}

int64_t vj_crypto_jwt_verify_eddsa(const VjNativeString* pk_hex, const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_verify_eddsa_impl(pk_hex, jwt);
}

int64_t vj_crypto_jwt_validate_eddsa(const VjNativeString* pk_hex, const VjNativeString* jwt, int64_t now_unix, const VjNativeString* expected_iss, const VjNativeString* expected_aud, int64_t leeway_sec, int64_t require_exp) {
    return vj::runtime::crypto_jwt_validate_eddsa_impl(pk_hex, jwt, now_unix, expected_iss, expected_aud, leeway_sec, require_exp);
}

int64_t vj_crypto_jwt_verify_hs256(const VjNativeString* secret, const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_verify_hs256_impl(secret, jwt);
}

int64_t vj_crypto_jwt_verify_hs384(const VjNativeString* secret, const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_verify_hs384_impl(secret, jwt);
}

int64_t vj_crypto_jwt_verify_hs512(const VjNativeString* secret, const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_verify_hs512_impl(secret, jwt);
}

int64_t vj_crypto_jwt_verify_rs256(const VjNativeString* pem, const VjNativeString* jwt) {
    return vj::runtime::crypto_jwt_verify_rs256_impl(pem, jwt);
}

VjNativeString* vj_crypto_jwt_sign_rs256(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* payload, const VjNativeString* header_json) {
    return vj::runtime::crypto_jwt_sign_rs256_impl(pem, password, payload, header_json);
}

VjNativeString* vj_crypto_rsa_oaep_encrypt(const VjNativeString* pem, const VjNativeString* plaintext, const VjNativeString* label) {
    return vj::runtime::crypto_rsa_oaep_encrypt_impl(pem, plaintext, label);
}

VjNativeString* vj_crypto_rsa_oaep_decrypt(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64, const VjNativeString* label) {
    return vj::runtime::crypto_rsa_oaep_decrypt_impl(pem, password, ciphertext_b64, label);
}

VjNativeString* vj_crypto_rsa_oaep_sha1_encrypt(const VjNativeString* pem, const VjNativeString* plaintext, const VjNativeString* label) {
    return vj::runtime::crypto_rsa_oaep_sha1_encrypt_impl(pem, plaintext, label);
}

VjNativeString* vj_crypto_rsa_oaep_sha1_decrypt(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64, const VjNativeString* label) {
    return vj::runtime::crypto_rsa_oaep_sha1_decrypt_impl(pem, password, ciphertext_b64, label);
}

VjNativeString* vj_crypto_rsa_pkcs1_encrypt(const VjNativeString* pem, const VjNativeString* plaintext) {
    return vj::runtime::crypto_rsa_pkcs1_encrypt_impl(pem, plaintext);
}

VjNativeString* vj_crypto_rsa_pkcs1_decrypt(const VjNativeString* pem, const VjNativeString* password, const VjNativeString* ciphertext_b64) {
    return vj::runtime::crypto_rsa_pkcs1_decrypt_impl(pem, password, ciphertext_b64);
}

VjNativeString* vj_crypto_nanoid(void) {
    return vj::runtime::crypto_nanoid_impl();
}

VjNativeString* vj_crypto_uuid(void) {
    return vj::runtime::crypto_uuid_impl();
}
}
