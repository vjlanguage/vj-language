/**
 * @file crypto.h
 * @brief VJ Cryptography Library
 *
 * Provides cryptographic functions including:
 * - Hashing (MD5, SHA-1, SHA-256, SHA-512)
 * - HMAC
 * - Symmetric encryption (AES, ChaCha20)
 * - Asymmetric encryption (RSA basics)
 * - Random number generation
 * - Base64 encoding/decoding
 * - Hex encoding/decoding
 *
 * Backend selection (compile-time, default production build):
 *   VJ_USE_LIBSODIUM — third-party backends (recommended, enabled by `-Dlibsodium=true`):
 *     • Random bytes          → libsodium randombytes_buf()
 *     • SHA-256 / SHA-512     → libsodium crypto_hash_sha256/512 (+ incremental state)
 *     • SHA-384               → mbedTLS mbedtls_sha512_* (is384)
 *     • HMAC-SHA256/512       → libsodium crypto_auth_hmacsha256/512_*
 *     • HKDF-SHA256/512       → libsodium crypto_kdf_hkdf_sha256/512_*
 *     • Constant-time compare → libsodium sodium_memcmp()
 *     • Secure zero           → libsodium sodium_memzero()
 *     • Zero check            → libsodium sodium_is_zero()
 *     • Base64 / Hex          → libsodium sodium_bin2base64 / sodium_bin2hex
 *     • MD5 / SHA-1           → mbedTLS mbedtls_md5_* / mbedtls_sha1_*
 *     • HMAC-SHA256/512       → libsodium crypto_auth_hmacsha256/512_* (one-shot + streaming)
 *     • HKDF-SHA256/512       → libsodium crypto_kdf_hkdf_sha256/512_* only
 *     • Password hashing      → libsodium Argon2id (crypto_pwhash); vj_pbkdf2 maps to Argon2id
 *     • XChaCha20-Poly1305    → libsodium crypto_aead_xchacha20poly1305_ietf_*
 *     • Ed25519 signatures    → libsodium crypto_sign_ed25519_*
 *     • EdDSA JWT (Ed25519)   → libsodium detached sign over JWS signing input (RFC 8037)
 *     • AES-256-GCM           → libsodium crypto_aead_aes256gcm
 *   VJ_USE_MBEDTLS (with libsodium) — mbedTLS 3.6 LTS gaps:
 *     • SHA-384               → mbedtls_sha512_* (native FIPS-384)
 *     • HMAC MD5/SHA1/SHA384  → mbedtls_md_hmac_*
 *     • HKDF MD5/SHA1/SHA384  → mbedtls_hkdf_*
 *     • RFC PBKDF2            → mbedtls_pkcs5_pbkdf2_hmac_ext (vj_pbkdf2_hmac)
 *     • AES ECB/CBC/CTR       → mbedTLS mbedtls_cipher_* (legacy interop; prefer GCM/XChaCha)
 *     • RSA verify (RS256)    → mbedTLS mbedtls_rsa_* (JWK n/e, SPKI/PEM tier B, PKCS#1 v1.5)
 *     • RSA sign (RS256)      → mbedTLS PKCS#8 private key import + mbedtls_rsa_pkcs1_sign
 *     • RSA sign (PS256)      → mbedTLS RSASSA-PSS + SHA-256
 *     • RSA-OAEP (SHA-256)    → mbedTLS mbedtls_rsa_rsaes_oaep_*
 *     • ES256 (P-256 JWT)     → mbedTLS ECDSA secp256r1 + pk_parse
 *     • ES384 (P-384 JWT)     → mbedTLS ECDSA secp384r1 + pk_parse
 *
 * Production builds require vendored libsodium + mbedTLS (scripts/build/tooling/vendor_phase92.sh).
 *
 * Selection guide for new vs legacy algorithms: docs/design/crypto-selection.md
 */

#ifndef VJ_CRYPTO_HPP
#define VJ_CRYPTO_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Hash Algorithm Types
// ============================================================================

/**
 * @brief Supported hash algorithms
 */
enum VjHashAlgorithm {
    VJ_HASH_MD5,        ///< MD5 (128-bit) - Not recommended for security
    VJ_HASH_SHA1,       ///< SHA-1 (160-bit) - Not recommended for security
    VJ_HASH_SHA256,     ///< SHA-256 (256-bit)
    VJ_HASH_SHA384,     ///< SHA-384 (384-bit)
    VJ_HASH_SHA512      ///< SHA-512 (512-bit)
};

// Hash output sizes
#define VJ_MD5_DIGEST_SIZE    16
#define VJ_SHA1_DIGEST_SIZE   20
#define VJ_SHA256_DIGEST_SIZE 32
#define VJ_SHA384_DIGEST_SIZE 48
#define VJ_SHA512_DIGEST_SIZE 64

#define VJ_MD5_BLOCK_SIZE     64
#define VJ_SHA1_BLOCK_SIZE    64
#define VJ_SHA256_BLOCK_SIZE  64
#define VJ_SHA384_BLOCK_SIZE  128
#define VJ_SHA512_BLOCK_SIZE  128

// ============================================================================
// Hash Contexts
// ============================================================================

#if defined(VJ_USE_LIBSODIUM) || defined(VJ_USE_MBEDTLS)
#include "mbedtls/md5.h"
#include "mbedtls/sha1.h"
typedef mbedtls_md5_context VjMD5Context;
typedef mbedtls_sha1_context VjSHA1Context;
#else
/** Backend-neutral storage for header-only C++ consumers without crypto deps. */
struct VjMD5Context {
    uint8_t opaque[256];
};
struct VjSHA1Context {
    uint8_t opaque[256];
};
#endif

/**
 * @brief SHA-256 context
 */
struct VjSHA256Context {
    uint32_t state[8];
    uint64_t count;
    uint8_t buffer[64];
};

/**
 * @brief SHA-512 context (SHA-384 uses mbedTLS state when VJ_USE_MBEDTLS is set)
 */
#if defined(VJ_USE_MBEDTLS) && defined(VJ_USE_LIBSODIUM)
#include "sodium.h"
#include "mbedtls/sha512.h"
struct VjSHA512Context {
    union {
        crypto_hash_sha512_state sodium;
        mbedtls_sha512_context mbedtls;
    } u;
    uint8_t use_mbedtls;
};
#else
struct VjSHA512Context {
    uint64_t state[8];
    uint64_t count[2];
    uint8_t buffer[128];
};
#endif

// ============================================================================
// MD5 Functions
// ============================================================================

/**
 * @brief Initialize MD5 context
 */
void vj_md5_init(VjMD5Context* ctx);

/**
 * @brief Update MD5 with data
 */
void vj_md5_update(VjMD5Context* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize MD5 and get digest
 */
void vj_md5_final(VjMD5Context* ctx, uint8_t digest[16]);

/**
 * @brief Compute MD5 of data in one call
 */
void vj_md5(const uint8_t* data, size_t len, uint8_t digest[16]);

// ============================================================================
// SHA-1 Functions
// ============================================================================

/**
 * @brief Initialize SHA-1 context
 */
void vj_sha1_init(VjSHA1Context* ctx);

/**
 * @brief Update SHA-1 with data
 */
void vj_sha1_update(VjSHA1Context* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize SHA-1 and get digest
 */
void vj_sha1_final(VjSHA1Context* ctx, uint8_t digest[20]);

/**
 * @brief Compute SHA-1 of data in one call
 */
void vj_sha1(const uint8_t* data, size_t len, uint8_t digest[20]);

// ============================================================================
// SHA-256 Functions
// ============================================================================

/**
 * @brief Initialize SHA-256 context
 */
void vj_sha256_init(VjSHA256Context* ctx);

/**
 * @brief Update SHA-256 with data
 */
void vj_sha256_update(VjSHA256Context* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize SHA-256 and get digest
 */
void vj_sha256_final(VjSHA256Context* ctx, uint8_t digest[32]);

/**
 * @brief Compute SHA-256 of data in one call
 */
void vj_sha256(const uint8_t* data, size_t len, uint8_t digest[32]);

// ============================================================================
// SHA-512 Functions
// ============================================================================

/**
 * @brief Initialize SHA-512 context
 */
void vj_sha512_init(VjSHA512Context* ctx);

/**
 * @brief Update SHA-512 with data
 */
void vj_sha512_update(VjSHA512Context* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize SHA-512 and get digest
 */
void vj_sha512_final(VjSHA512Context* ctx, uint8_t digest[64]);

/**
 * @brief Compute SHA-512 of data in one call
 */
void vj_sha512(const uint8_t* data, size_t len, uint8_t digest[64]);

// ============================================================================
// SHA-384 Functions
// ============================================================================

/**
 * @brief Initialize SHA-384 context
 */
void vj_sha384_init(VjSHA512Context* ctx);

/**
 * @brief Update SHA-384 with data (uses SHA-512 context)
 */
void vj_sha384_update(VjSHA512Context* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize SHA-384 and get digest
 */
void vj_sha384_final(VjSHA512Context* ctx, uint8_t digest[48]);

/**
 * @brief Compute SHA-384 of data in one call
 */
void vj_sha384(const uint8_t* data, size_t len, uint8_t digest[48]);

// ============================================================================
// Generic Hash Functions
// ============================================================================

/**
 * @brief Get digest size for algorithm
 */
size_t vj_hash_digest_size(VjHashAlgorithm algo);

/**
 * @brief Get block size for algorithm
 */
size_t vj_hash_block_size(VjHashAlgorithm algo);

/**
 * @brief Compute hash of data using specified algorithm
 * @param algo The hash algorithm to use
 * @param data Input data
 * @param len Length of input data
 * @param digest Output buffer (must be large enough for algorithm)
 * @return true on success, false on failure
 */
bool vj_hash(VjHashAlgorithm algo, const uint8_t* data, size_t len, uint8_t* digest);

/**
 * @brief Compute hash of string
 */
bool vj_hash_string(VjHashAlgorithm algo, const char* str, uint8_t* digest);

// ============================================================================
// HMAC Functions
// ============================================================================

#ifdef VJ_USE_LIBSODIUM
#include "sodium.h"

#define VJ_HMAC_BACKEND_SODIUM  0
#define VJ_HMAC_BACKEND_MBEDTLS 1

#ifdef VJ_USE_MBEDTLS
#include "mbedtls/md.h"
#endif

/**
 * @brief HMAC context (libsodium SHA-256/512; mbedTLS MD5/SHA1/SHA384 when enabled)
 */
struct VjHMACContext {
    VjHashAlgorithm algo = VJ_HASH_SHA256;
    bool active = false;
    uint8_t backend = VJ_HMAC_BACKEND_SODIUM;
    union {
        crypto_auth_hmacsha256_state sha256;
        crypto_auth_hmacsha512_state sha512;
#ifdef VJ_USE_MBEDTLS
        mbedtls_md_context_t md;
#endif
    } state{};
};
#else
/** Backend-neutral storage for header-only C++ consumers without crypto deps. */
struct VjHMACContext {
    uint8_t opaque[512]{};
};
#endif

/**
 * @brief Initialize or reset an HMAC context
 *
 * Production: SHA256/512 via libsodium; MD5/SHA1/SHA384 via mbedTLS when VJ_USE_MBEDTLS is set.
 */
void vj_hmac_init(VjHMACContext* ctx, VjHashAlgorithm algo,
                  const uint8_t* key, size_t key_len);

/**
 * @brief Update HMAC with data
 */
void vj_hmac_update(VjHMACContext* ctx, const uint8_t* data, size_t len);

/**
 * @brief Finalize HMAC and get MAC
 */
void vj_hmac_final(VjHMACContext* ctx, uint8_t* mac);

/**
 * @brief Compute HMAC in one call
 *
 * Production: SHA256/512 via libsodium; MD5/SHA1/SHA384 via mbedTLS when VJ_USE_MBEDTLS is set.
 */
bool vj_hmac(VjHashAlgorithm algo, const uint8_t* key, size_t key_len,
             const uint8_t* data, size_t data_len, uint8_t* mac);

// ============================================================================
// AES Encryption
// ============================================================================

#define VJ_AES128_KEY_SIZE 16
#define VJ_AES192_KEY_SIZE 24
#define VJ_AES256_KEY_SIZE 32
#define VJ_AES_BLOCK_SIZE  16
#define VJ_AES256GCM_KEY_SIZE   32
#define VJ_AES256GCM_NONCE_SIZE 12
#define VJ_AES256GCM_TAG_SIZE   16

/**
 * @brief AES key size
 */
enum VjAESKeySize {
    VJ_AES_128 = 128,
    VJ_AES_192 = 192,
    VJ_AES_256 = 256
};

/**
 * @brief AES mode
 */
enum VjAESMode {
    VJ_AES_MODE_ECB,    ///< Electronic Codebook (mbedTLS; legacy interop only)
    VJ_AES_MODE_CBC,    ///< Cipher Block Chaining (mbedTLS)
    VJ_AES_MODE_CTR,    ///< Counter mode (mbedTLS)
    VJ_AES_MODE_GCM     ///< AES-256-GCM (libsodium)
};

#ifdef VJ_USE_LIBSODIUM

#define VJ_AES_GCM_STATE_BYTES 512
#define VJ_AES_BACKEND_GCM     0
#define VJ_AES_BACKEND_LEGACY  1

#if defined(VJ_USE_MBEDTLS)
#include "mbedtls/cipher.h"
struct VjAESGcmState {
    uint8_t key[VJ_AES256GCM_KEY_SIZE];
    uint8_t npub[VJ_AES256GCM_NONCE_SIZE];
    uint8_t aead_state[VJ_AES_GCM_STATE_BYTES];
    bool aead_ready;
};

struct VjAESContext {
    uint8_t backend;
    bool decrypt;
    VjAESMode mode;
    union {
        VjAESGcmState gcm;
        mbedtls_cipher_context_t cipher;
    } u;
};
#else
struct VjAESContext {
    uint8_t key[VJ_AES256GCM_KEY_SIZE];
    uint8_t npub[VJ_AES256GCM_NONCE_SIZE];
    VjAESMode mode;
    bool decrypt;
    uint8_t aead_state[VJ_AES_GCM_STATE_BYTES];
    bool aead_ready;
};
#endif

#else
/** Backend-neutral storage for header-only C++ consumers without crypto deps. */
struct VjAESContext {
    uint8_t opaque[512];
};
#endif

/**
 * @brief AES-256-GCM encrypt (libsodium backend).
 *
 * Output length is plaintext_len + VJ_AES256GCM_TAG_SIZE.
 */
bool vj_aead_aes256gcm_encrypt(const uint8_t* key,
                               const uint8_t* nonce,
                               const uint8_t* ad, size_t ad_len,
                               const uint8_t* plaintext, size_t plaintext_len,
                               uint8_t* ciphertext, size_t ciphertext_capacity,
                               size_t* ciphertext_len_out);

/**
 * @brief AES-256-GCM decrypt (libsodium backend).
 */
bool vj_aead_aes256gcm_decrypt(const uint8_t* key,
                               const uint8_t* nonce,
                               const uint8_t* ad, size_t ad_len,
                               const uint8_t* ciphertext, size_t ciphertext_len,
                               uint8_t* plaintext, size_t plaintext_capacity,
                               size_t* plaintext_len_out);

/**
 * @brief Initialize AES context for encryption
 *
 * GCM: VJ_AES_256 + VJ_AES_MODE_GCM, @p iv is VJ_AES256GCM_NONCE_SIZE bytes (libsodium).
 * ECB/CBC/CTR: mbedTLS backend; @p iv is 16 bytes (NULL only for ECB).
 */
bool vj_aes_init_encrypt(VjAESContext* ctx, VjAESKeySize key_size,
                         const uint8_t* key, VjAESMode mode, const uint8_t* iv);

/**
 * @brief Initialize AES context for decryption
 */
bool vj_aes_init_decrypt(VjAESContext* ctx, VjAESKeySize key_size,
                         const uint8_t* key, VjAESMode mode, const uint8_t* iv);

/**
 * @brief Encrypt data with AES
 */
bool vj_aes_encrypt(VjAESContext* ctx, const uint8_t* input,
                    uint8_t* output, size_t len);

/**
 * @brief Decrypt data with AES
 */
bool vj_aes_decrypt(VjAESContext* ctx, const uint8_t* input,
                    uint8_t* output, size_t len);

/**
 * @brief Encrypt with PKCS7 padding
 */
size_t vj_aes_encrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                             uint8_t* output, size_t output_capacity);

/**
 * @brief Decrypt and remove PKCS7 padding
 */
size_t vj_aes_decrypt_padded(VjAESContext* ctx, const uint8_t* input, size_t input_len,
                             uint8_t* output, size_t output_capacity);

#ifdef VJ_USE_LIBSODIUM

#define VJ_XCHACHA20POLY1305_KEYBYTES   32
#define VJ_XCHACHA20POLY1305_NONCEBYTES  24
#define VJ_XCHACHA20POLY1305_TAG_SIZE    16

/**
 * @brief XChaCha20-Poly1305 encrypt (IETF, 24-byte nonce).
 *
 * Output length is plaintext_len + VJ_XCHACHA20POLY1305_TAG_SIZE.
 */
bool vj_aead_xchacha20poly1305_encrypt(const uint8_t* key,
                                       const uint8_t* nonce,
                                       const uint8_t* ad, size_t ad_len,
                                       const uint8_t* plaintext, size_t plaintext_len,
                                       uint8_t* ciphertext, size_t ciphertext_capacity,
                                       size_t* ciphertext_len_out);

/**
 * @brief XChaCha20-Poly1305 decrypt (IETF, 24-byte nonce).
 */
bool vj_aead_xchacha20poly1305_decrypt(const uint8_t* key,
                                       const uint8_t* nonce,
                                       const uint8_t* ad, size_t ad_len,
                                       const uint8_t* ciphertext, size_t ciphertext_len,
                                       uint8_t* plaintext, size_t plaintext_capacity,
                                       size_t* plaintext_len_out);

#endif /* VJ_USE_LIBSODIUM */

// ============================================================================
// JWT claim validation (RS256 / PS256 / HS256 / HS384 / HS512 / ES256 / ES384 / EdDSA)
// ============================================================================

#if defined(VJ_USE_LIBSODIUM) || defined(VJ_USE_MBEDTLS)

enum VjJwtStatus {
    VJ_JWT_OK = 0,
    VJ_JWT_ERR_FORMAT,
    VJ_JWT_ERR_ALG,
    VJ_JWT_ERR_SIGNATURE,
    VJ_JWT_ERR_EXPIRED,
    VJ_JWT_ERR_NOT_YET_VALID,
    VJ_JWT_ERR_ISSUER,
    VJ_JWT_ERR_AUDIENCE,
    VJ_JWT_ERR_PAYLOAD,
    VJ_JWT_ERR_REQUIRED_CLAIM,
};

struct VjJwtValidationOptions {
    int64_t now_unix;
    uint32_t leeway_sec;
    const char* expected_iss;
    const char* expected_aud;
    bool require_exp;
    bool require_nbf;
};

#endif

// ============================================================================
// RSA Public-Key Verify (mbedTLS tier A/B + JWT RS256)
// ============================================================================

#if defined(VJ_USE_MBEDTLS)

#include "mbedtls/rsa.h"

/**
 * @brief RSA public key (mbedTLS backend, PKCS#1 v1.5 verify).
 *
 * Import via vj_rsa_public_from_raw() (JWK @c n / @c e),
 * vj_rsa_public_from_spki_der(), vj_rsa_public_from_pem(), or
 * vj_rsa_public_from_jwk_base64url().
 */
struct VjRSAPublicKey {
    mbedtls_rsa_context rsa;
    bool ready;
};

/**
 * @brief Initialize an RSA public key object.
 */
void vj_rsa_public_key_init(VjRSAPublicKey* key);

/**
 * @brief Release RSA public key resources.
 */
void vj_rsa_public_key_free(VjRSAPublicKey* key);

/**
 * @brief RSA modulus size in bytes (0 if key is not ready).
 */
size_t vj_rsa_modulus_bytes(const VjRSAPublicKey* key);

/**
 * @brief Import RSA public key from raw big-endian modulus and exponent (JWK n/e).
 */
bool vj_rsa_public_from_raw(VjRSAPublicKey* key,
                            const uint8_t* modulus, size_t modulus_len,
                            const uint8_t* exponent, size_t exponent_len);

/**
 * @brief Import RSA public key from DER SubjectPublicKeyInfo (SPKI).
 */
bool vj_rsa_public_from_spki_der(VjRSAPublicKey* key,
                               const uint8_t* der, size_t der_len);

/**
 * @brief Import RSA public key from PEM (SPKI or PKCS#1 RSA PUBLIC KEY).
 *
 * @p pem must be null-terminated.
 */
bool vj_rsa_public_from_pem(VjRSAPublicKey* key, const char* pem);

/**
 * @brief Import RSA public key from JWK @c n / @c e (base64url, no padding).
 */
bool vj_rsa_public_from_jwk_base64url(VjRSAPublicKey* key,
                                      const char* n_b64url, size_t n_b64url_len,
                                      const char* e_b64url, size_t e_b64url_len);

/**
 * @brief Verify PKCS#1 v1.5 RSA signature over a SHA-256 digest (RS256 core).
 */
bool vj_rsa_verify_sha256_pkcs1(const VjRSAPublicKey* key,
                                const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                                const uint8_t* signature, size_t signature_len);

/**
 * @brief Verify RS256: SHA-256(message) then PKCS#1 v1.5 RSA verify (JWT interop).
 */
bool vj_rsa_verify_rs256(const VjRSAPublicKey* key,
                         const uint8_t* message, size_t message_len,
                         const uint8_t* signature, size_t signature_len);

/**
 * @brief Verify a compact JWT using RS256 (signature only; no exp/nbf/aud checks).
 *
 * Validates the third segment as base64url PKCS#1 v1.5 signature over
 * @c header.payload (UTF-8 bytes before the second dot).
 */
bool vj_jwt_verify_rs256(const VjRSAPublicKey* key,
                         const char* jwt, size_t jwt_len);

/**
 * @brief Verify RS256 JWT signature and validate exp, nbf, iss, aud claims.
 */
VjJwtStatus vj_jwt_validate_rs256(const VjRSAPublicKey* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

/**
 * @brief RSA private key (mbedTLS backend, PKCS#1 v1.5 sign).
 *
 * Import via vj_rsa_private_from_pkcs8_der() or vj_rsa_private_from_pem().
 */
struct VjRSAPrivateKey {
    mbedtls_rsa_context rsa;
    bool ready;
};

void vj_rsa_private_key_init(VjRSAPrivateKey* key);
void vj_rsa_private_key_free(VjRSAPrivateKey* key);

/**
 * @brief Import unencrypted or password-protected PKCS#8 private key (DER).
 *
 * @p password NULL for unencrypted keys.
 */
bool vj_rsa_private_from_pkcs8_der(VjRSAPrivateKey* key,
                                   const uint8_t* der, size_t der_len,
                                   const char* password);

/**
 * @brief Import PKCS#8 private key from PEM (encrypted or plain).
 *
 * @p pem must be null-terminated. @p password NULL for unencrypted keys.
 */
bool vj_rsa_private_from_pem(VjRSAPrivateKey* key, const char* pem, const char* password);

/**
 * @brief Derive public key material from a loaded private key.
 */
bool vj_rsa_public_from_private(const VjRSAPrivateKey* priv, VjRSAPublicKey* pub);

/**
 * @brief Sign PKCS#1 v1.5 RSA signature over a SHA-256 digest (RS256 core).
 */
bool vj_rsa_sign_sha256_pkcs1(const VjRSAPrivateKey* key,
                              const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                              uint8_t* signature, size_t signature_capacity,
                              size_t* signature_len);

/**
 * @brief Sign RS256: SHA-256(message) then PKCS#1 v1.5 RSA sign.
 */
bool vj_rsa_sign_rs256(const VjRSAPrivateKey* key,
                       const uint8_t* message, size_t message_len,
                       uint8_t* signature, size_t signature_capacity,
                       size_t* signature_len);

/**
 * @brief Verify PKCS#1 v2.1 PSS RSA signature over a SHA-256 digest (PS256 core).
 */
bool vj_rsa_verify_sha256_pss(const VjRSAPublicKey* key,
                              const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                              const uint8_t* signature, size_t signature_len);

/**
 * @brief Verify PS256: SHA-256(message) then RSASSA-PSS verify.
 */
bool vj_rsa_verify_ps256(const VjRSAPublicKey* key,
                         const uint8_t* message, size_t message_len,
                         const uint8_t* signature, size_t signature_len);

/**
 * @brief Sign PKCS#1 v2.1 PSS RSA signature over a SHA-256 digest (PS256 core).
 */
bool vj_rsa_sign_sha256_pss(const VjRSAPrivateKey* key,
                            const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                            uint8_t* signature, size_t signature_capacity,
                            size_t* signature_len);

/**
 * @brief Sign PS256: SHA-256(message) then RSASSA-PSS sign.
 */
bool vj_rsa_sign_ps256(const VjRSAPrivateKey* key,
                       const uint8_t* message, size_t message_len,
                       uint8_t* signature, size_t signature_capacity,
                       size_t* signature_len);

/**
 * @brief Verify compact JWT using PS256 (signature only).
 */
bool vj_jwt_verify_ps256(const VjRSAPublicKey* key,
                         const char* jwt, size_t jwt_len);

/**
 * @brief Verify PS256 JWT signature and validate exp, nbf, iss, aud claims.
 */
VjJwtStatus vj_jwt_validate_ps256(const VjRSAPublicKey* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

/**
 * @brief Create a compact PS256 JWT.
 */
bool vj_jwt_sign_ps256(const VjRSAPrivateKey* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

bool vj_rsa_oaep_sha256_encrypt(const VjRSAPublicKey* key,
                                 const uint8_t* label, size_t label_len,
                                 const uint8_t* plaintext, size_t plaintext_len,
                                 uint8_t* ciphertext, size_t ciphertext_capacity);

bool vj_rsa_oaep_sha256_decrypt(const VjRSAPrivateKey* key,
                                 const uint8_t* label, size_t label_len,
                                 const uint8_t* ciphertext, size_t ciphertext_len,
                                 uint8_t* plaintext, size_t plaintext_capacity,
                                 size_t* plaintext_len);

/**
 * @brief RSA-OAEP encrypt with SHA-1 hash/MGF1 (legacy interop only).
 *
 * Use only when a partner system requires OAEP-SHA1 parameters.
 */
bool vj_rsa_oaep_sha1_encrypt(const VjRSAPublicKey* key,
                              const uint8_t* label, size_t label_len,
                              const uint8_t* plaintext, size_t plaintext_len,
                              uint8_t* ciphertext, size_t ciphertext_capacity);

/**
 * @brief RSA-OAEP decrypt with SHA-1 hash/MGF1 (legacy interop only).
 */
bool vj_rsa_oaep_sha1_decrypt(const VjRSAPrivateKey* key,
                              const uint8_t* label, size_t label_len,
                              const uint8_t* ciphertext, size_t ciphertext_len,
                              uint8_t* plaintext, size_t plaintext_capacity,
                              size_t* plaintext_len);

/**
 * @brief PKCS#1 v1.5 RSA encryption (legacy interop only; prefer OAEP-SHA256).
 */
bool vj_rsa_pkcs1_v15_encrypt(const VjRSAPublicKey* key,
                              const uint8_t* plaintext, size_t plaintext_len,
                              uint8_t* ciphertext, size_t ciphertext_capacity);

/**
 * @brief PKCS#1 v1.5 RSA decryption (legacy interop only).
 */
bool vj_rsa_pkcs1_v15_decrypt(const VjRSAPrivateKey* key,
                              const uint8_t* ciphertext, size_t ciphertext_len,
                              uint8_t* plaintext, size_t plaintext_capacity,
                              size_t* plaintext_len);

/**
 * @brief Create a compact RS256 JWT from JSON header/payload segments.
 *
 * Uses default @c {"alg":"RS256","typ":"JWT"} when @p header_json is NULL.
 */
bool vj_jwt_sign_rs256(const VjRSAPrivateKey* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

#include "mbedtls/pk.h"

/**
 * @brief P-256 ECDSA key for ES256 (public or private).
 */
struct VjES256Key {
    mbedtls_pk_context pk;
    bool ready;
};

void vj_es256_key_init(VjES256Key* key);
void vj_es256_key_free(VjES256Key* key);

bool vj_es256_public_from_spki_der(VjES256Key* key,
                                   const uint8_t* der, size_t der_len);
bool vj_es256_public_from_pem(VjES256Key* key, const char* pem);
bool vj_es256_private_from_pkcs8_der(VjES256Key* key,
                                     const uint8_t* der, size_t der_len,
                                     const char* password);
bool vj_es256_private_from_pem(VjES256Key* key, const char* pem, const char* password);

bool vj_es256_verify_sha256(const VjES256Key* key,
                            const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                            const uint8_t* signature_raw, size_t signature_raw_len);
bool vj_es256_sign_sha256(const VjES256Key* key,
                          const uint8_t hash[VJ_SHA256_DIGEST_SIZE],
                          uint8_t* signature_raw, size_t signature_capacity,
                          size_t* signature_len);
bool vj_es256_sign_es256(const VjES256Key* key,
                         const uint8_t* message, size_t message_len,
                         uint8_t* signature_raw, size_t signature_capacity,
                         size_t* signature_len);

bool vj_jwt_verify_es256(const VjES256Key* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_es256(const VjES256Key* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);
bool vj_jwt_sign_es256(const VjES256Key* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

/**
 * @brief P-384 ECDSA key for ES384 (public or private).
 */
struct VjES384Key {
    mbedtls_pk_context pk;
    bool ready;
};

void vj_es384_key_init(VjES384Key* key);
void vj_es384_key_free(VjES384Key* key);

bool vj_es384_public_from_spki_der(VjES384Key* key,
                                   const uint8_t* der, size_t der_len);
bool vj_es384_public_from_pem(VjES384Key* key, const char* pem);
bool vj_es384_private_from_pkcs8_der(VjES384Key* key,
                                     const uint8_t* der, size_t der_len,
                                     const char* password);
bool vj_es384_private_from_pem(VjES384Key* key, const char* pem, const char* password);

bool vj_es384_verify_sha384(const VjES384Key* key,
                            const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                            const uint8_t* signature_raw, size_t signature_raw_len);
bool vj_es384_sign_sha384(const VjES384Key* key,
                          const uint8_t hash[VJ_SHA384_DIGEST_SIZE],
                          uint8_t* signature_raw, size_t signature_capacity,
                          size_t* signature_len);
bool vj_es384_sign_es384(const VjES384Key* key,
                         const uint8_t* message, size_t message_len,
                         uint8_t* signature_raw, size_t signature_capacity,
                         size_t* signature_len);

bool vj_jwt_verify_es384(const VjES384Key* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_es384(const VjES384Key* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);
bool vj_jwt_sign_es384(const VjES384Key* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

#endif /* VJ_USE_MBEDTLS */

#if defined(VJ_USE_LIBSODIUM)

/**
 * @brief Verify compact JWT using HS256 (HMAC-SHA256).
 */
bool vj_jwt_verify_hs256(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len);

/**
 * @brief Verify HS256 JWT signature and validate exp, nbf, iss, aud claims.
 */
VjJwtStatus vj_jwt_validate_hs256(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

/**
 * @brief Create compact HS256 JWT.
 */
bool vj_jwt_sign_hs256(const uint8_t* secret, size_t secret_len,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

/**
 * @brief Verify compact JWT using HS384 (HMAC-SHA384, legacy interop).
 */
bool vj_jwt_verify_hs384(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len);

VjJwtStatus vj_jwt_validate_hs384(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

bool vj_jwt_sign_hs384(const uint8_t* secret, size_t secret_len,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

/**
 * @brief Verify compact JWT using HS512 (HMAC-SHA512, legacy interop).
 */
bool vj_jwt_verify_hs512(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len);

VjJwtStatus vj_jwt_validate_hs512(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

bool vj_jwt_sign_hs512(const uint8_t* secret, size_t secret_len,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

#endif /* VJ_USE_LIBSODIUM */

// ============================================================================
// Random Number Generation
// ============================================================================

/**
 * @brief Crypto-secure random number generator
 */
struct VjCryptoRandom;

/**
 * @brief Create a crypto-secure RNG
 */
VjCryptoRandom* vj_crypto_random_create(void);

/**
 * @brief Free RNG
 */
void vj_crypto_random_free(VjCryptoRandom* rng);

/**
 * @brief Generate random bytes
 */
bool vj_crypto_random_bytes(VjCryptoRandom* rng, uint8_t* buffer, size_t len);

/**
 * @brief Generate random bytes using global RNG
 */
bool vj_random_bytes(uint8_t* buffer, size_t len);

/**
 * @brief Generate random uint32
 */
uint32_t vj_random_uint32(void);

/**
 * @brief Generate random uint64
 */
uint64_t vj_random_uint64(void);

/**
 * @brief Generate random number in range [0, max)
 */
uint32_t vj_random_range(uint32_t max);

/**
 * @brief Generate random UUID v4 (RFC 9562 via modern-uuid)
 */
void vj_random_uuid(char* buffer, size_t buffer_size);

/**
 * @brief Generate a URL-safe NanoID string (21 chars, ai/nanoid compatible).
 * @return Heap-allocated C string; caller must vj_heap_free().
 */
char* vj_nanoid_generate(void);

/**
 * @brief Generate a lowercase UUID v4 string.
 * @return Heap-allocated C string; caller must vj_heap_free().
 */
char* vj_uuid_v4_generate(void);

// ============================================================================
// Base64 Encoding/Decoding
// ============================================================================

/**
 * @brief Calculate base64 encoded length
 */
size_t vj_base64_encode_len(size_t input_len);

/**
 * @brief Calculate base64 decoded length
 */
size_t vj_base64_decode_len(const char* input, size_t input_len);

/**
 * @brief Encode data to base64
 * @return Pointer to output buffer on success, NULL on failure
 */
char* vj_base64_encode(const uint8_t* data, size_t len, char* output, size_t output_size);

/**
 * @brief Decode base64 to data
 * @return Decoded length, or 0 on failure
 */
size_t vj_base64_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size);

/**
 * @brief Encode to base64 (allocates)
 */
char* vj_base64_encode_alloc(const uint8_t* data, size_t len);

/**
 * @brief Decode base64 (allocates)
 */
uint8_t* vj_base64_decode_alloc(const char* input, size_t* output_len);

/**
 * @brief Calculate base64url decoded length (RFC 4648 §5, no padding)
 */
size_t vj_base64url_decode_len(const char* input, size_t input_len);

/**
 * @brief Decode base64url to data (JWT/JWK)
 * @return Decoded length, or 0 on failure
 */
size_t vj_base64url_decode(const char* input, size_t input_len,
                           uint8_t* output, size_t output_size);

/**
 * @brief Calculate base64url encoded length (RFC 4648 §5, no padding)
 */
size_t vj_base64url_encode_len(size_t input_len);

/**
 * @brief Encode data to base64url (JWT/JWK)
 * @return Encoded length excluding NUL, or 0 on failure
 */
size_t vj_base64url_encode(const uint8_t* data, size_t len,
                           char* output, size_t output_size);

// ============================================================================
// Hex Encoding/Decoding
// ============================================================================

/**
 * @brief Encode bytes to hex string
 */
char* vj_hex_encode(const uint8_t* data, size_t len, char* output, size_t output_size);

/**
 * @brief Decode hex string to bytes
 */
size_t vj_hex_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size);

/**
 * @brief Encode to hex (allocates)
 */
char* vj_hex_encode_alloc(const uint8_t* data, size_t len);

/**
 * @brief Decode hex (allocates)
 */
uint8_t* vj_hex_decode_alloc(const char* input, size_t* output_len);

// ============================================================================
// Password-Based Key Derivation
// ============================================================================

#ifdef VJ_USE_LIBSODIUM

#define VJ_PWHASH_SALTBYTES 16
#define VJ_PWHASH_BYTES_MIN 16

/**
 * @brief Derive key using Argon2id (libsodium crypto_pwhash).
 *
 * @p salt_len must be exactly VJ_PWHASH_SALTBYTES (16).
 */
bool vj_pwhash_argon2id(const uint8_t* password, size_t password_len,
                        const uint8_t* salt, size_t salt_len,
                        unsigned long long opslimit, size_t memlimit,
                        uint8_t* key, size_t key_len);

/** @brief Argon2id with libsodium interactive cost preset. */
bool vj_pwhash_argon2id_interactive(const uint8_t* password, size_t password_len,
                                    const uint8_t* salt, size_t salt_len,
                                    uint8_t* key, size_t key_len);

/** @brief Argon2id with libsodium moderate cost preset. */
bool vj_pwhash_argon2id_moderate(const uint8_t* password, size_t password_len,
                                 const uint8_t* salt, size_t salt_len,
                                 uint8_t* key, size_t key_len);

/** @brief Argon2id with libsodium sensitive cost preset. */
bool vj_pwhash_argon2id_sensitive(const uint8_t* password, size_t password_len,
                                  const uint8_t* salt, size_t salt_len,
                                  uint8_t* key, size_t key_len);

#endif /* VJ_USE_LIBSODIUM */

/**
 * @brief Derive key using PBKDF2 (fallback build) or Argon2id (libsodium build).
 *
 * When VJ_USE_LIBSODIUM is enabled:
 * - Uses Argon2id via vj_pwhash_argon2id(); @p algo is ignored.
 * - @p salt_len must be VJ_PWHASH_SALTBYTES (16).
 * - @p iterations maps to Argon2 cost: under 10k interactive, under 100k moderate, else sensitive.
 *
 * Use vj_pbkdf2_hmac() for RFC 2898 PBKDF2 (mbedTLS).
 */
bool vj_pbkdf2(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
               const uint8_t* salt, size_t salt_len, uint32_t iterations,
               uint8_t* key, size_t key_len);

/**
 * @brief Derive key using RFC 2898 PBKDF2-HMAC (mbedTLS when VJ_USE_MBEDTLS is set).
 *
 * Available in production builds for legacy interop (e.g. PKCS#8, WPA). Prefer
 * vj_pwhash_argon2id() or vj_pbkdf2() (Argon2id) for new password storage.
 */
bool vj_pbkdf2_hmac(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,
                    const uint8_t* salt, size_t salt_len, uint32_t iterations,
                    uint8_t* key, size_t key_len);

#define VJ_BCRYPT_HASH_SIZE 64

/** @brief Return true when @p hash looks like a bcrypt string ($2a$, $2b$, $2y$). */
bool vj_bcrypt_is_hash(const char* hash);

/** @brief Hash @p password with bcrypt. @p work_factor defaults to 12 when outside 4..31. */
bool vj_bcrypt_hash_password(const char* password, int work_factor, char hash[VJ_BCRYPT_HASH_SIZE]);

/** @brief Constant-time bcrypt password verification. */
bool vj_bcrypt_verify_password(const char* password, const char* hash);

#ifdef VJ_USE_LIBSODIUM

#define VJ_ED25519_PUBLICKEYBYTES  32
#define VJ_ED25519_SECRETKEYBYTES  64
#define VJ_ED25519_SEEDBYTES       32
#define VJ_ED25519_SIGNATUREBYTES  64

/** @brief Generate Ed25519 key pair. */
bool vj_ed25519_keypair(uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                        uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES]);

/** @brief Derive Ed25519 key pair from a 32-byte seed. */
bool vj_ed25519_seed_keypair(uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                             uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES],
                             const uint8_t seed[VJ_ED25519_SEEDBYTES]);

/** @brief Create detached Ed25519 signature. */
bool vj_ed25519_sign(uint8_t signature[VJ_ED25519_SIGNATUREBYTES],
                     const uint8_t* message, size_t message_len,
                     const uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES]);

/** @brief Verify detached Ed25519 signature (constant-time). */
bool vj_ed25519_verify(const uint8_t signature[VJ_ED25519_SIGNATUREBYTES],
                       const uint8_t* message, size_t message_len,
                       const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES]);

/**
 * @brief Verify compact JWT using EdDSA (Ed25519, RFC 8037).
 *
 * New JWTs should prefer this over RS256/HS256/ES256. Legacy interop only
 * when the issuer requires RSA/EC HMAC algorithms.
 */
bool vj_jwt_verify_eddsa(const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                         const char* jwt, size_t jwt_len);

/** @brief Verify EdDSA JWT signature and validate exp, nbf, iss, aud claims. */
VjJwtStatus vj_jwt_validate_eddsa(const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts);

/** @brief Create compact EdDSA JWT (default header @c {"alg":"EdDSA","typ":"JWT"}). */
bool vj_jwt_sign_eddsa(const uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES],
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len);

#endif /* VJ_USE_LIBSODIUM */

// ============================================================================
// Constant-Time Comparison
// ============================================================================

/**
 * @brief Compare two byte arrays in constant time
 */
bool vj_crypto_compare(const uint8_t* a, const uint8_t* b, size_t len);

/**
 * @brief Check if memory is all zeros in constant time
 */
bool vj_crypto_is_zero(const uint8_t* data, size_t len);

// ============================================================================
// HKDF (HMAC-based Key Derivation Function)
// ============================================================================

/**
 * @brief HKDF-Extract: Extract pseudorandom key from input key material
 * @param algo Hash algorithm
 * @param salt Salt (optional, can be NULL)
 * @param salt_len Salt length
 * @param ikm Input key material
 * @param ikm_len IKM length
 * @param prk Output pseudorandom key (must be hash_size bytes)
 * @return true on success
 */
bool vj_hkdf_extract(VjHashAlgorithm algo,
                     const uint8_t* salt, size_t salt_len,
                     const uint8_t* ikm, size_t ikm_len,
                     uint8_t* prk);

/**
 * @brief HKDF-Expand: Expand pseudorandom key to desired length
 * @param algo Hash algorithm
 * @param prk Pseudorandom key (from extract)
 * @param prk_len PRK length
 * @param info Context/application info (optional)
 * @param info_len Info length
 * @param okm Output key material buffer
 * @param okm_len Desired output length
 * @return true on success
 */
bool vj_hkdf_expand(VjHashAlgorithm algo,
                    const uint8_t* prk, size_t prk_len,
                    const uint8_t* info, size_t info_len,
                    uint8_t* okm, size_t okm_len);

/**
 * @brief HKDF: Full extract-and-expand
 * @param algo Hash algorithm
 * @param salt Salt (optional)
 * @param salt_len Salt length
 * @param ikm Input key material
 * @param ikm_len IKM length
 * @param info Context info (optional)
 * @param info_len Info length
 * @param okm Output key material
 * @param okm_len Desired output length
 * @return true on success
 */
bool vj_hkdf(VjHashAlgorithm algo,
             const uint8_t* salt, size_t salt_len,
             const uint8_t* ikm, size_t ikm_len,
             const uint8_t* info, size_t info_len,
             uint8_t* okm, size_t okm_len);

// ============================================================================
// Signature Verification
// ============================================================================

/**
 * @brief Verify HMAC-based signature (constant-time)
 * @param algo Hash algorithm
 * @param key Secret key
 * @param key_len Key length
 * @param message Message that was signed
 * @param message_len Message length
 * @param signature Signature to verify
 * @param signature_len Signature length
 * @return true if signature is valid
 */
bool vj_verify_hmac_signature(VjHashAlgorithm algo,
                              const uint8_t* key, size_t key_len,
                              const uint8_t* message, size_t message_len,
                              const uint8_t* signature, size_t signature_len);

/**
 * @brief Compute keyed hash for signing
 * @param algo Hash algorithm
 * @param key Secret key
 * @param key_len Key length
 * @param message Message to sign
 * @param message_len Message length
 * @param signature Output signature buffer
 * @param signature_len Size of signature buffer (should be >= hash size)
 * @return true on success
 */
bool vj_create_hmac_signature(VjHashAlgorithm algo,
                              const uint8_t* key, size_t key_len,
                              const uint8_t* message, size_t message_len,
                              uint8_t* signature, size_t signature_len);

/**
 * @brief Get hash digest size for an algorithm
 * @param algo Hash algorithm
 * @return Digest size in bytes, or 0 if invalid
 */
size_t vj_hash_digest_size(VjHashAlgorithm algo);

// ============================================================================
// Secure Memory Operations
// ============================================================================

/**
 * @brief Securely zero memory (won't be optimized away)
 */
void vj_secure_zero(void* ptr, size_t len);

/**
 * @brief Allocate secure memory
 */
void* vj_secure_alloc(size_t size);

/**
 * @brief Free secure memory (zeros before free)
 */
void vj_secure_free(void* ptr, size_t size);

#endif // VJ_CRYPTO_H
