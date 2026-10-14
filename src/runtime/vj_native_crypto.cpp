/**
 * @file vj_native_crypto.cpp
 * @brief Crypto builtins for LLVM native executables.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/crypto.hpp"
#include "vj/crypto_jwt_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>

#ifdef VJ_USE_LIBSODIUM
#endif

namespace vj::runtime {

// forward declarations from vj_native_crypto_impl.hpp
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

// Public functions use the C ABI; retain explicit internal linkage for the
// native crypto conversion and parsing helpers.
// NOLINTBEGIN(misc-use-anonymous-namespace)

static const char* native_crypto_cstr(const VjNativeString* s) {
    return s ? vj_native_string_data(s) : "";
}

static int64_t native_crypto_len(const VjNativeString* s) {
    return s ? vj_native_string_length(s) : 0;
}

static const char* optional_password(const VjNativeString* s) {
    if (!s || native_crypto_len(s) == 0) {
        return nullptr;
    }
    return native_crypto_cstr(s);
}

static const char* optional_json_header(const VjNativeString* s, size_t* out_len) {
    if (!s || native_crypto_len(s) == 0) {
        *out_len = 0;
        return nullptr;
    }
    *out_len = (size_t)native_crypto_len(s);
    return native_crypto_cstr(s);
}

static VjNativeString* native_crypto_from_cstr(const char* text) {
    if (!text) {
        return vj_string_from_bytes("", 0);
    }
    return vj_string_from_bytes(text, (int64_t)strlen(text));
}

static VjNativeString* native_crypto_from_bytes(const uint8_t* data, size_t len) {
    if (!data) {
        return vj_string_from_bytes("", 0);
    }
    return vj_string_from_bytes(reinterpret_cast<const char*>(data), (int64_t)len);
}

static bool hex_to_bytes(const char* hex, size_t hex_len, uint8_t* out, size_t out_len) {
    if (!hex || !out || hex_len != out_len * 2) {
        return false;
    }
    for (size_t i = 0; i < hex_len; i++) {
        char const c = hex[i];
        if ((c < '0' || c > '9') && (c < 'a' || c > 'f') && (c < 'A' || c > 'F')) {
            return false;
        }
    }
    // The public API order is input, input length, output, output capacity.
    // NOLINTNEXTLINE(readability-suspicious-call-argument)
    return vj_hex_decode(hex, hex_len, out, out_len) == out_len;
}

VjNativeString* crypto_sha256_hex_impl(const VjNativeString* data) {
    if (!data) {
        return vj_string_from_bytes("", 0);
    }

    const char* input = native_crypto_cstr(data);
    int64_t input_len = native_crypto_len(data);
    input_len = std::max<int64_t>(input_len, 0);

    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(reinterpret_cast<const uint8_t*>(input), (size_t)input_len, digest);

    char hex[(VJ_SHA256_DIGEST_SIZE * 2) + 1];
    if (!vj_hex_encode(digest, sizeof(digest), hex, sizeof(hex))) {
        return vj_string_from_bytes("", 0);
    }
    return native_crypto_from_cstr(hex);
}

VjNativeString* crypto_bcrypt_hash_impl(const VjNativeString* password, int64_t work_factor) {
    if (!password || native_crypto_len(password) <= 0) {
        return vj_string_from_bytes("", 0);
    }

    int factor = (int)work_factor;
    if (factor <= 0) {
        factor = 12;
    }

    char hash[VJ_BCRYPT_HASH_SIZE];
    if (!vj_bcrypt_hash_password(native_crypto_cstr(password), factor, hash)) {
        return vj_string_from_bytes("", 0);
    }
    return native_crypto_from_cstr(hash);
}

int64_t crypto_bcrypt_verify_impl(const VjNativeString* password, const VjNativeString* hash) {
    if (!password || !hash || native_crypto_len(password) <= 0 || native_crypto_len(hash) <= 0) {
        return 0;
    }
    return vj_bcrypt_verify_password(native_crypto_cstr(password), native_crypto_cstr(hash)) ? 1
                                                                                              : 0;
}

#ifdef VJ_USE_LIBSODIUM

VjNativeString* crypto_ed25519_keypair_impl(void) {
    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk[VJ_ED25519_SECRETKEYBYTES];
    if (!vj_ed25519_keypair(pk, sk)) {
        return vj_string_from_bytes("", 0);
    }

    char pub_hex[(VJ_ED25519_PUBLICKEYBYTES * 2) + 1];
    char sk_hex[(VJ_ED25519_SECRETKEYBYTES * 2) + 1];
    if (!vj_hex_encode(pk, sizeof(pk), pub_hex, sizeof(pub_hex)) ||
        !vj_hex_encode(sk, sizeof(sk), sk_hex, sizeof(sk_hex))) {
        return vj_string_from_bytes("", 0);
    }

    char out[((VJ_ED25519_PUBLICKEYBYTES + VJ_ED25519_SECRETKEYBYTES) * 2) + 2];
    int const n = snprintf(out, sizeof(out), "%s|%s", pub_hex, sk_hex);
    if (n <= 0 || (size_t)n >= sizeof(out)) {
        return vj_string_from_bytes("", 0);
    }
    return native_crypto_from_cstr(out);
}

static bool parse_ed25519_secret_hex(const VjNativeString* sk_hex, uint8_t* sk, size_t sk_len) {
    return (sk_hex != nullptr) &&
           hex_to_bytes(native_crypto_cstr(sk_hex), (size_t)native_crypto_len(sk_hex), sk, sk_len);
}

static bool parse_ed25519_public_hex(const VjNativeString* pk_hex, uint8_t* pk, size_t pk_len) {
    return (pk_hex != nullptr) &&
           hex_to_bytes(native_crypto_cstr(pk_hex), (size_t)native_crypto_len(pk_hex), pk, pk_len);
}

VjNativeString* crypto_jwt_sign_eddsa_impl(const VjNativeString* sk_hex,
                                         const VjNativeString* payload,
                                         const VjNativeString* header_json) {
    if (!sk_hex || !payload) {
        return vj_string_from_bytes("", 0);
    }

    uint8_t sk[VJ_ED25519_SECRETKEYBYTES];
    if (!parse_ed25519_secret_hex(sk_hex, sk, VJ_ED25519_SECRETKEYBYTES)) {
        return vj_string_from_bytes("", 0);
    }

    size_t header_len = 0;
    const char* header = optional_json_header(header_json, &header_len);

    char jwt[8192];
    size_t jwt_len = 0;
    if (!vj_jwt_sign_eddsa(sk, header, header_len, native_crypto_cstr(payload),
                           (size_t)native_crypto_len(payload), jwt, sizeof(jwt), &jwt_len)) {
        return vj_string_from_bytes("", 0);
    }
    return native_crypto_from_bytes(reinterpret_cast<const uint8_t*>(jwt), jwt_len);
}

VjNativeString* crypto_jwt_header_kid_impl(const VjNativeString* jwt) {
    if (!jwt) {
        return native_crypto_from_cstr("");
    }
    char kid[128];
    size_t kid_len = 0;
    if (!vj::stdlib::vj_jwt_extract_header_kid_impl(
            native_crypto_cstr(jwt), (size_t)native_crypto_len(jwt),
            kid, sizeof(kid), &kid_len)) {
        return native_crypto_from_cstr("");
    }
    return native_crypto_from_bytes(reinterpret_cast<const uint8_t*>(kid), kid_len);
}

VjNativeString* crypto_jwt_payload_json_impl(const VjNativeString* jwt) {
    if (!jwt) {
        return native_crypto_from_cstr("");
    }
    char payload[8192];
    size_t payload_len = 0;
    if (!vj::stdlib::vj_jwt_extract_payload_impl(
            native_crypto_cstr(jwt), (size_t)native_crypto_len(jwt),
            payload, sizeof(payload), &payload_len)) {
        return native_crypto_from_cstr("");
    }
    return native_crypto_from_bytes(reinterpret_cast<const uint8_t*>(payload), payload_len);
}

int64_t crypto_jwt_verify_eddsa_impl(const VjNativeString* pk_hex, const VjNativeString* jwt) {
    if (!pk_hex || !jwt) {
        return 0;
    }

    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    if (!parse_ed25519_public_hex(pk_hex, pk, VJ_ED25519_PUBLICKEYBYTES)) {
        return 0;
    }
    return vj_jwt_verify_eddsa(pk, native_crypto_cstr(jwt), (size_t)native_crypto_len(jwt)) ? 1
                                                                                             : 0;
}

int64_t crypto_jwt_validate_eddsa_impl(const VjNativeString* pk_hex, const VjNativeString* jwt,
                                     int64_t now_unix, const VjNativeString* expected_iss,
                                     const VjNativeString* expected_aud, int64_t leeway_sec,
                                     int64_t require_exp) {
    if (!pk_hex || !jwt) {
        return (int64_t)VJ_JWT_ERR_FORMAT;
    }

    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    if (!parse_ed25519_public_hex(pk_hex, pk, VJ_ED25519_PUBLICKEYBYTES)) {
        return (int64_t)VJ_JWT_ERR_FORMAT;
    }

    const char* iss = nullptr;
    const char* aud = nullptr;
    if (expected_iss && native_crypto_len(expected_iss) > 0) {
        iss = native_crypto_cstr(expected_iss);
    }
    if (expected_aud && native_crypto_len(expected_aud) > 0) {
        aud = native_crypto_cstr(expected_aud);
    }

    VjJwtValidationOptions const opts = {
        .now_unix = now_unix,
        .leeway_sec = (uint32_t)leeway_sec,
        .expected_iss = iss,
        .expected_aud = aud,
        .require_exp = require_exp != 0,
        .require_nbf = false,
    };

    return (int64_t)vj_jwt_validate_eddsa(pk, native_crypto_cstr(jwt),
                                          (size_t)native_crypto_len(jwt), &opts);
}

int64_t crypto_jwt_verify_hs256_impl(const VjNativeString* secret, const VjNativeString* jwt) {
    if (!secret || !jwt) {
        return 0;
    }
    return vj_jwt_verify_hs256(reinterpret_cast<const uint8_t*>(native_crypto_cstr(secret)),
                               (size_t)native_crypto_len(secret), native_crypto_cstr(jwt),
                               (size_t)native_crypto_len(jwt))
               ? 1
               : 0;
}

int64_t crypto_jwt_verify_hs384_impl(const VjNativeString* secret, const VjNativeString* jwt) {
    if (!secret || !jwt) {
        return 0;
    }
    return vj_jwt_verify_hs384(reinterpret_cast<const uint8_t*>(native_crypto_cstr(secret)),
                               (size_t)native_crypto_len(secret), native_crypto_cstr(jwt),
                               (size_t)native_crypto_len(jwt))
               ? 1
               : 0;
}

int64_t crypto_jwt_verify_hs512_impl(const VjNativeString* secret, const VjNativeString* jwt) {
    if (!secret || !jwt) {
        return 0;
    }
    return vj_jwt_verify_hs512(reinterpret_cast<const uint8_t*>(native_crypto_cstr(secret)),
                               (size_t)native_crypto_len(secret), native_crypto_cstr(jwt),
                               (size_t)native_crypto_len(jwt))
               ? 1
               : 0;
}

#endif /* VJ_USE_LIBSODIUM */

#ifdef VJ_USE_MBEDTLS

int64_t crypto_jwt_verify_rs256_impl(const VjNativeString* pem, const VjNativeString* jwt) {
    if (!pem || !jwt) {
        return 0;
    }

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    bool ok = false;
    if (vj_rsa_public_from_pem(&key, native_crypto_cstr(pem))) {
        ok = vj_jwt_verify_rs256(&key, native_crypto_cstr(jwt), (size_t)native_crypto_len(jwt));
    }
    vj_rsa_public_key_free(&key);
    return ok ? 1 : 0;
}

VjNativeString* crypto_jwt_sign_rs256_impl(const VjNativeString* pem, const VjNativeString* password,
                                         const VjNativeString* payload,
                                         const VjNativeString* header_json) {
    if (!pem || !payload) {
        return vj_string_from_bytes("", 0);
    }

    size_t header_len = 0;
    const char* header = optional_json_header(header_json, &header_len);

    VjRSAPrivateKey key;
    vj_rsa_private_key_init(&key);
    char jwt[8192];
    size_t jwt_len = 0;
    bool const ok =
        vj_rsa_private_from_pem(&key, native_crypto_cstr(pem), optional_password(password)) &&
        vj_jwt_sign_rs256(&key, header, header_len, native_crypto_cstr(payload),
                          (size_t)native_crypto_len(payload), jwt, sizeof(jwt), &jwt_len);
    vj_rsa_private_key_free(&key);

    if (!ok) {
        return vj_string_from_bytes("", 0);
    }
    return native_crypto_from_bytes(reinterpret_cast<const uint8_t*>(jwt), jwt_len);
}

VjNativeString* crypto_rsa_oaep_encrypt_impl(const VjNativeString* pem,
                                           const VjNativeString* plaintext,
                                           const VjNativeString* label) {
    if (!pem || !plaintext) {
        return vj_string_from_bytes("", 0);
    }

    const uint8_t* label_bytes = nullptr;
    size_t label_len = 0;
    if (label && native_crypto_len(label) > 0) {
        label_bytes = reinterpret_cast<const uint8_t*>(native_crypto_cstr(label));
        label_len = (size_t)native_crypto_len(label);
    }

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    if (!vj_rsa_public_from_pem(&key, native_crypto_cstr(pem))) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    size_t const modulus = vj_rsa_modulus_bytes(&key);
    if (modulus == 0) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    uint8_t* ciphertext = reinterpret_cast<uint8_t*>(vj_heap_alloc(modulus));
    if (!ciphertext) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    bool const ok =
        vj_rsa_oaep_sha256_encrypt(&key, label_bytes, label_len,
                                   reinterpret_cast<const uint8_t*>(native_crypto_cstr(plaintext)),
                                   (size_t)native_crypto_len(plaintext), ciphertext, modulus);
    vj_rsa_public_key_free(&key);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (ok) {
        char* encoded = vj_base64_encode_alloc(ciphertext, modulus);
        if (encoded) {
            result = native_crypto_from_cstr(encoded);
            vj_heap_free(encoded);
        }
    }
    vj_secure_zero(ciphertext, modulus);
    vj_heap_free(ciphertext);
    return result;
}

static VjNativeString* native_rsa_oaep_decrypt(
    bool (*decrypt_fn)(const VjRSAPrivateKey*, const uint8_t*, size_t, const uint8_t*, size_t,
                       uint8_t*, size_t, size_t*),
    const VjNativeString* pem, const VjNativeString* password,
    const VjNativeString* ciphertext_b64, const VjNativeString* label) {
    if (!pem || !ciphertext_b64) {
        return vj_string_from_bytes("", 0);
    }

    const uint8_t* label_bytes = nullptr;
    size_t label_len = 0;
    if (label && native_crypto_len(label) > 0) {
        label_bytes = reinterpret_cast<const uint8_t*>(native_crypto_cstr(label));
        label_len = (size_t)native_crypto_len(label);
    }

    size_t ciphertext_len = 0;
    uint8_t* ciphertext =
        vj_base64_decode_alloc(native_crypto_cstr(ciphertext_b64), &ciphertext_len);
    if (!ciphertext || ciphertext_len == 0) {
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    VjRSAPrivateKey key;
    vj_rsa_private_key_init(&key);
    if (!vj_rsa_private_from_pem(&key, native_crypto_cstr(pem), optional_password(password))) {
        vj_rsa_private_key_free(&key);
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    size_t modulus = 0;
    VjRSAPublicKey pub;
    vj_rsa_public_key_init(&pub);
    if (vj_rsa_public_from_private(&key, &pub)) {
        modulus = vj_rsa_modulus_bytes(&pub);
    }
    vj_rsa_public_key_free(&pub);

    if (modulus == 0) {
        vj_rsa_private_key_free(&key);
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    uint8_t* plaintext = reinterpret_cast<uint8_t*>(vj_heap_alloc(modulus));
    size_t plaintext_len = 0;
    bool const ok =
        (plaintext != nullptr) && decrypt_fn(&key, label_bytes, label_len, ciphertext,
                                             ciphertext_len, plaintext, modulus, &plaintext_len);
    vj_rsa_private_key_free(&key);
    vj_heap_free(ciphertext);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (ok && plaintext_len > 0) {
        result = native_crypto_from_bytes(plaintext, plaintext_len);
    }
    if (plaintext) {
        vj_secure_zero(plaintext, modulus);
        vj_heap_free(plaintext);
    }
    return result;
}

VjNativeString* crypto_rsa_oaep_decrypt_impl(const VjNativeString* pem, const VjNativeString* password,
                                           const VjNativeString* ciphertext_b64,
                                           const VjNativeString* label) {
    return native_rsa_oaep_decrypt(vj_rsa_oaep_sha256_decrypt, pem, password, ciphertext_b64,
                                   label);
}

VjNativeString* crypto_rsa_oaep_sha1_encrypt_impl(const VjNativeString* pem,
                                                const VjNativeString* plaintext,
                                                const VjNativeString* label) {
    if (!pem || !plaintext) {
        return vj_string_from_bytes("", 0);
    }

    const uint8_t* label_bytes = nullptr;
    size_t label_len = 0;
    if (label && native_crypto_len(label) > 0) {
        label_bytes = reinterpret_cast<const uint8_t*>(native_crypto_cstr(label));
        label_len = (size_t)native_crypto_len(label);
    }

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    if (!vj_rsa_public_from_pem(&key, native_crypto_cstr(pem))) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    size_t const modulus = vj_rsa_modulus_bytes(&key);
    if (modulus == 0) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    uint8_t* ciphertext = reinterpret_cast<uint8_t*>(vj_heap_alloc(modulus));
    if (!ciphertext) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    bool const ok =
        vj_rsa_oaep_sha1_encrypt(&key, label_bytes, label_len,
                                 reinterpret_cast<const uint8_t*>(native_crypto_cstr(plaintext)),
                                 (size_t)native_crypto_len(plaintext), ciphertext, modulus);
    vj_rsa_public_key_free(&key);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (ok) {
        char* encoded = vj_base64_encode_alloc(ciphertext, modulus);
        if (encoded) {
            result = native_crypto_from_cstr(encoded);
            vj_heap_free(encoded);
        }
    }
    vj_secure_zero(ciphertext, modulus);
    vj_heap_free(ciphertext);
    return result;
}

VjNativeString* crypto_rsa_oaep_sha1_decrypt_impl(const VjNativeString* pem,
                                                const VjNativeString* password,
                                                const VjNativeString* ciphertext_b64,
                                                const VjNativeString* label) {
    return native_rsa_oaep_decrypt(vj_rsa_oaep_sha1_decrypt, pem, password, ciphertext_b64, label);
}

VjNativeString* crypto_rsa_pkcs1_encrypt_impl(const VjNativeString* pem,
                                            const VjNativeString* plaintext) {
    if (!pem || !plaintext) {
        return vj_string_from_bytes("", 0);
    }

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    if (!vj_rsa_public_from_pem(&key, native_crypto_cstr(pem))) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    size_t const modulus = vj_rsa_modulus_bytes(&key);
    if (modulus == 0) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    uint8_t* ciphertext = reinterpret_cast<uint8_t*>(vj_heap_alloc(modulus));
    if (!ciphertext) {
        vj_rsa_public_key_free(&key);
        return vj_string_from_bytes("", 0);
    }

    bool const ok = vj_rsa_pkcs1_v15_encrypt(
        &key, reinterpret_cast<const uint8_t*>(native_crypto_cstr(plaintext)),
        (size_t)native_crypto_len(plaintext), ciphertext, modulus);
    vj_rsa_public_key_free(&key);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (ok) {
        char* encoded = vj_base64_encode_alloc(ciphertext, modulus);
        if (encoded) {
            result = native_crypto_from_cstr(encoded);
            vj_heap_free(encoded);
        }
    }
    vj_secure_zero(ciphertext, modulus);
    vj_heap_free(ciphertext);
    return result;
}

VjNativeString* crypto_rsa_pkcs1_decrypt_impl(const VjNativeString* pem, const VjNativeString* password,
                                            const VjNativeString* ciphertext_b64) {
    if (!pem || !ciphertext_b64) {
        return vj_string_from_bytes("", 0);
    }

    size_t ciphertext_len = 0;
    uint8_t* ciphertext =
        vj_base64_decode_alloc(native_crypto_cstr(ciphertext_b64), &ciphertext_len);
    if (!ciphertext || ciphertext_len == 0) {
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    VjRSAPrivateKey key;
    vj_rsa_private_key_init(&key);
    if (!vj_rsa_private_from_pem(&key, native_crypto_cstr(pem), optional_password(password))) {
        vj_rsa_private_key_free(&key);
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    size_t modulus = 0;
    VjRSAPublicKey pub;
    vj_rsa_public_key_init(&pub);
    if (vj_rsa_public_from_private(&key, &pub)) {
        modulus = vj_rsa_modulus_bytes(&pub);
    }
    vj_rsa_public_key_free(&pub);

    if (modulus == 0) {
        vj_rsa_private_key_free(&key);
        vj_heap_free(ciphertext);
        return vj_string_from_bytes("", 0);
    }

    uint8_t* plaintext = reinterpret_cast<uint8_t*>(vj_heap_alloc(modulus));
    size_t plaintext_len = 0;
    bool const ok =
        (plaintext != nullptr) && vj_rsa_pkcs1_v15_decrypt(&key, ciphertext, ciphertext_len,
                                                           plaintext, modulus, &plaintext_len);
    vj_rsa_private_key_free(&key);
    vj_heap_free(ciphertext);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (ok && plaintext_len > 0) {
        result = native_crypto_from_bytes(plaintext, plaintext_len);
    }
    if (plaintext) {
        vj_secure_zero(plaintext, modulus);
        vj_heap_free(plaintext);
    }
    return result;
}

#endif /* VJ_USE_MBEDTLS */

VjNativeString* crypto_nanoid_impl(void) {
    char* id = vj_nanoid_generate();
    if (!id) {
        return vj_string_from_bytes("", 0);
    }
    VjNativeString* result = native_crypto_from_cstr(id);
    vj_heap_free(id);
    return result;
}

VjNativeString* crypto_uuid_impl(void) {
    char* id = vj_uuid_v4_generate();
    if (!id) {
        return vj_string_from_bytes("", 0);
    }
    VjNativeString* result = native_crypto_from_cstr(id);
    vj_heap_free(id);
    return result;
}

// NOLINTEND(misc-use-anonymous-namespace)

} // namespace vj::runtime
