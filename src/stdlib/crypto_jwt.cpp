/**
 * @file crypto_jwt.cpp
 * @brief JWT sign/verify and claim validation (RS256, PS256, HS256, HS384, HS512, ES256, ES384, EdDSA).
 */

#include "../utils/vj_alloc.hpp"
#include "vj/crypto_jwt_impl.hpp"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#define vj_jwt_verify_rs256 vj_jwt_verify_rs256_impl
#define vj_jwt_validate_rs256 vj_jwt_validate_rs256_impl
#define vj_jwt_sign_rs256 vj_jwt_sign_rs256_impl
#define vj_jwt_verify_ps256 vj_jwt_verify_ps256_impl
#define vj_jwt_validate_ps256 vj_jwt_validate_ps256_impl
#define vj_jwt_sign_ps256 vj_jwt_sign_ps256_impl
#define vj_jwt_verify_es256 vj_jwt_verify_es256_impl
#define vj_jwt_validate_es256 vj_jwt_validate_es256_impl
#define vj_jwt_sign_es256 vj_jwt_sign_es256_impl
#define vj_jwt_verify_es384 vj_jwt_verify_es384_impl
#define vj_jwt_validate_es384 vj_jwt_validate_es384_impl
#define vj_jwt_sign_es384 vj_jwt_sign_es384_impl
#define vj_jwt_verify_hs256 vj_jwt_verify_hs256_impl
#define vj_jwt_validate_hs256 vj_jwt_validate_hs256_impl
#define vj_jwt_sign_hs256 vj_jwt_sign_hs256_impl
#define vj_jwt_verify_hs384 vj_jwt_verify_hs384_impl
#define vj_jwt_validate_hs384 vj_jwt_validate_hs384_impl
#define vj_jwt_sign_hs384 vj_jwt_sign_hs384_impl
#define vj_jwt_verify_hs512 vj_jwt_verify_hs512_impl
#define vj_jwt_validate_hs512 vj_jwt_validate_hs512_impl
#define vj_jwt_sign_hs512 vj_jwt_sign_hs512_impl
#define vj_jwt_verify_eddsa vj_jwt_verify_eddsa_impl
#define vj_jwt_validate_eddsa vj_jwt_validate_eddsa_impl
#define vj_jwt_sign_eddsa vj_jwt_sign_eddsa_impl

#if defined(VJ_USE_LIBSODIUM) || defined(VJ_USE_MBEDTLS)

#define VJ_JWT_MAX_HEADER_BYTES 512u
#define VJ_JWT_MAX_PAYLOAD_BYTES 8192u
#define VJ_JWT_MAX_SIG_BYTES 512u
#define VJ_HS256_MAC_BYTES 32u
#define VJ_ES256_SIG_BYTES 64u
#define VJ_ES384_SIG_BYTES 96u

namespace vj::stdlib {

namespace {

struct VjJwtParts {
    const char* signing_input;
    size_t signing_input_len;
    const char* header_b64;
    size_t header_b64_len;
    const char* payload_b64;
    size_t payload_b64_len;
    const char* sig_b64;
    size_t sig_b64_len;
};

} // namespace

static const char* vj_jwt_find_dot(const char* start, const char* end) {
    for (const char* p = start; p < end; p++) {
        if (*p == '.') {
            return p;
        }
    }
    return nullptr;
}

static bool vj_jwt_parse_parts(const char* jwt, size_t jwt_len, VjJwtParts* parts) {
    if (!jwt || jwt_len == 0 || !parts) {
        return false;
    }

    memset(parts, 0, sizeof(*parts));

    const char* end = jwt + jwt_len;
    const char* dot1 = vj_jwt_find_dot(jwt, end);
    if (!dot1 || dot1 == jwt) {
        return false;
    }

    const char* dot2 = vj_jwt_find_dot(dot1 + 1, end);
    if (!dot2 || dot2 == dot1 + 1) {
        return false;
    }

    if (vj_jwt_find_dot(dot2 + 1, end) != nullptr) {
        return false;
    }

    parts->header_b64 = jwt;
    parts->header_b64_len = (size_t)(dot1 - jwt);
    parts->payload_b64 = dot1 + 1;
    parts->payload_b64_len = (size_t)(dot2 - parts->payload_b64);
    parts->sig_b64 = dot2 + 1;
    parts->sig_b64_len = (size_t)(end - parts->sig_b64);
    parts->signing_input = jwt;
    parts->signing_input_len = (size_t)(dot2 - jwt);

    return parts->header_b64_len > 0 &&
           parts->payload_b64_len > 0 &&
           parts->sig_b64_len > 0;
}

static bool vj_jwt_decode_segment(const char* b64, size_t b64_len,
                                  char* out, size_t out_cap, size_t* out_len) {
    if (!b64 || b64_len == 0 || !out || out_cap == 0) {
        return false;
    }

    size_t const decoded = vj_base64url_decode(b64, b64_len, (uint8_t*)out, out_cap - 1);
    if (decoded == 0 || decoded >= out_cap) {
        return false;
    }

    out[decoded] = '\0';
    if (out_len) {
        *out_len = decoded;
    }
    return true;
}

static bool vj_jwt_header_alg_is(const char* header_b64, size_t header_b64_len,
                                 const char* expected_alg) {
    char header[VJ_JWT_MAX_HEADER_BYTES];
    if (!vj_jwt_decode_segment(header_b64, header_b64_len, header, sizeof(header), nullptr)) {
        return false;
    }

    const char* alg = strstr(header, "\"alg\"");
    if (!alg) {
        return false;
    }

    alg = strchr(alg, ':');
    if (!alg) {
        return false;
    }
    alg++;

    while (*alg == ' ' || *alg == '\t') {
        alg++;
    }

    if (*alg != '"') {
        return false;
    }
    alg++;

    size_t const expected_len = strlen(expected_alg);
    return strncmp(alg, expected_alg, expected_len) == 0 && alg[expected_len] == '"';
}

static bool vj_jwt_skip_ws(const char** p, const char* end) {
    while (*p < end && (**p == ' ' || **p == '\t' || **p == '\n' || **p == '\r')) {
        (*p)++;
    }
    return *p < end;
}

static bool vj_jwt_parse_int64(const char** p, const char* end, int64_t* out) {
    if (!vj_jwt_skip_ws(p, end)) {
        return false;
    }

    int negative = 0;
    if (**p == '-') {
        negative = 1;
        (*p)++;
    }

    if (*p >= end || !isdigit((unsigned char)**p)) {
        return false;
    }

    int64_t value = 0;
    while (*p < end && isdigit((unsigned char)**p)) {
        int const digit = **p - '0';
        if (value > (INT64_MAX - digit) / 10) {
            return false;
        }
        value = (value * 10) + digit;
        (*p)++;
    }

    if (negative) {
        value = -value;
    }

    *out = value;
    return true;
}

static bool vj_jwt_find_claim(const char* json, size_t json_len,
                              const char* claim, const char** value_start,
                              const char** value_end) {
    if (!json || !claim || !value_start || !value_end) {
        return false;
    }

    char needle[64];
    int const n = snprintf(needle, sizeof(needle), "\"%s\"", claim);
    if (n <= 0 || (size_t)n >= sizeof(needle)) {
        return false;
    }

    const char* pos = json;
    const char* end = json + json_len;
    while (pos < end) {
        const char* hit = strstr(pos, needle);
        if (!hit || hit >= end) {
            return false;
        }

        if (hit > json && (hit[-1] == '_' || isalnum((unsigned char)hit[-1]))) {
            pos = hit + 1;
            continue;
        }

        const char* p = hit + (size_t)n;
        if (!vj_jwt_skip_ws(&p, end) || p >= end || *p != ':') {
            pos = hit + 1;
            continue;
        }
        p++;
        if (!vj_jwt_skip_ws(&p, end)) {
            return false;
        }

        *value_start = p;
        if (*p == '"') {
            p++;
            while (p < end) {
                if (*p == '\\') {
                    p += 2;
                    continue;
                }
                if (*p == '"') {
                    *value_end = p;
                    return true;
                }
                p++;
            }
            return false;
        }

        if (*p == '[' || *p == '{') {
            int depth = 0;
            do {
                if (*p == '[' || *p == '{') {
                    depth++;
                } else if (*p == ']' || *p == '}') {
                    depth--;
                }
                p++;
            } while (p < end && depth > 0);
            *value_end = p;
            return depth == 0;
        }

        while (p < end && *p != ',' && *p != '}') {
            p++;
        }
        *value_end = p;
        return true;
    }

    return false;
}

static bool vj_jwt_claim_numericdate(const char* json, size_t json_len,
                                     const char* claim, int64_t* out, bool* found) {
    const char* start = nullptr;
    const char* end = nullptr;
    *found = false;

    if (!vj_jwt_find_claim(json, json_len, claim, &start, &end)) {
        return true;
    }

    *found = true;
    return vj_jwt_parse_int64(&start, end, out);
}

static bool vj_jwt_string_equals(const char* value, size_t value_len, const char* expected) {
    if (!expected) {
        return true;
    }
    size_t const expected_len = strlen(expected);
    return value_len == expected_len && memcmp(value, expected, expected_len) == 0;
}

static bool vj_jwt_claim_string_matches(const char* json, size_t json_len,
                                        const char* claim, const char* expected) {
    if (!expected) {
        return true;
    }

    const char* start = nullptr;
    const char* end = nullptr;
    if (!vj_jwt_find_claim(json, json_len, claim, &start, &end)) {
        return false;
    }

    if (*start != '"') {
        return false;
    }

    return vj_jwt_string_equals(start + 1, (size_t)(end - start - 1), expected);
}

static bool vj_jwt_audience_matches(const char* json, size_t json_len, const char* expected_aud) {
    if (!expected_aud) {
        return true;
    }

    const char* start = nullptr;
    const char* end = nullptr;
    if (!vj_jwt_find_claim(json, json_len, "aud", &start, &end)) {
        return false;
    }

    if (*start == '"') {
        return vj_jwt_string_equals(start + 1, (size_t)(end - start - 1), expected_aud);
    }

    if (*start != '[') {
        return false;
    }

    const char* p = start + 1;
    while (p < end) {
        if (!vj_jwt_skip_ws(&p, end)) {
            break;
        }
        if (p >= end || *p == ']') {
            break;
        }
        if (*p != '"') {
            return false;
        }
        p++;
        const char* str_start = p;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                p++;
            }
            p++;
        }
        if (p >= end || *p != '"') {
            return false;
        }
        if (vj_jwt_string_equals(str_start, (size_t)(p - str_start), expected_aud)) {
            return true;
        }
        p++;
        if (!vj_jwt_skip_ws(&p, end)) {
            break;
        }
        if (p < end && *p == ',') {
            p++;
        }
    }

    return false;
}

static int64_t vj_jwt_now_unix(int64_t now_unix) {
    if (now_unix != 0) {
        return now_unix;
    }
    return (int64_t)time(nullptr);
}

static VjJwtValidationOptions vj_jwt_default_validation_opts(void) {
    VjJwtValidationOptions opts = {
        .now_unix = 0,
        .leeway_sec = 0,
        .expected_iss = nullptr,
        .expected_aud = nullptr,
        .require_exp = true,
        .require_nbf = false,
    };
    return opts;
}

static VjJwtStatus vj_jwt_validate_payload_claims(const char* payload_b64, size_t payload_b64_len,
                                                  const VjJwtValidationOptions* opts) {
    char payload[VJ_JWT_MAX_PAYLOAD_BYTES];
    size_t payload_len = 0;
    if (!vj_jwt_decode_segment(payload_b64, payload_b64_len,
                               payload, sizeof(payload), &payload_len)) {
        return VJ_JWT_ERR_PAYLOAD;
    }

    VjJwtValidationOptions const default_opts = vj_jwt_default_validation_opts();
    if (!opts) {
        opts = &default_opts;
    }

    int64_t const now = vj_jwt_now_unix(opts->now_unix);
    int64_t const leeway = (int64_t)opts->leeway_sec;

    bool has_exp = false;
    int64_t exp = 0;
    if (!vj_jwt_claim_numericdate(payload, payload_len, "exp", &exp, &has_exp)) {
        return VJ_JWT_ERR_PAYLOAD;
    }
    if (opts->require_exp && !has_exp) {
        return VJ_JWT_ERR_REQUIRED_CLAIM;
    }
    if (has_exp && now > exp + leeway) {
        return VJ_JWT_ERR_EXPIRED;
    }

    bool has_nbf = false;
    int64_t nbf = 0;
    if (!vj_jwt_claim_numericdate(payload, payload_len, "nbf", &nbf, &has_nbf)) {
        return VJ_JWT_ERR_PAYLOAD;
    }
    if (opts->require_nbf && !has_nbf) {
        return VJ_JWT_ERR_REQUIRED_CLAIM;
    }
    if (has_nbf && now + leeway < nbf) {
        return VJ_JWT_ERR_NOT_YET_VALID;
    }

    if (opts->expected_iss &&
        !vj_jwt_claim_string_matches(payload, payload_len, "iss", opts->expected_iss)) {
        return VJ_JWT_ERR_ISSUER;
    }

    if (opts->expected_aud &&
        !vj_jwt_audience_matches(payload, payload_len, opts->expected_aud)) {
        return VJ_JWT_ERR_AUDIENCE;
    }

    return VJ_JWT_OK;
}

static bool vj_jwt_sign_segments(const char* header_json, size_t header_json_len, // NOLINT(readability-function-size): fixed ABI-shaped signing arguments.
                                 const char* payload_json, size_t payload_json_len,
                                 const uint8_t* signature, size_t signature_len,
                                 char* jwt_out, size_t jwt_out_capacity,
                                 size_t* jwt_out_len) {
    if (!payload_json || payload_json_len == 0 || !signature || signature_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    size_t const sig_b64_cap = vj_base64url_encode_len(signature_len);

    if (header_b64_cap == 0 || payload_b64_cap == 0 || sig_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    char* sig_b64 = (char*)vj_heap_alloc(sig_b64_cap);
    if (!signing || !header_b64 || !payload_b64 || !sig_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        vj_heap_free(sig_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0 ||
        vj_base64url_encode(signature, signature_len, sig_b64, sig_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        vj_heap_free(sig_b64);
        return false;
    }

    int n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1,
                     "%s.%s", header_b64, payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        vj_heap_free(sig_b64);
        return false;
    }

    n = snprintf(jwt_out, jwt_out_capacity, "%s.%s", signing, sig_b64);
    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);
    vj_heap_free(sig_b64);

    if (n <= 0 || (size_t)n >= jwt_out_capacity) {
        return false;
    }

    if (jwt_out_len) {
        *jwt_out_len = (size_t)n;
    }
    return true;
}

#endif /* VJ_USE_LIBSODIUM || VJ_USE_MBEDTLS */

#ifdef VJ_USE_MBEDTLS

bool vj_jwt_verify_rs256(const VjRSAPublicKey* key, const char* jwt, size_t jwt_len) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    size_t const sig_len = vj_rsa_modulus_bytes(key);
    if (sig_len == 0 || sig_len > VJ_JWT_MAX_SIG_BYTES) {
        return false;
    }

    uint8_t signature[VJ_JWT_MAX_SIG_BYTES];
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len, signature, sig_len) != sig_len) {
        return false;
    }

    return vj_rsa_verify_rs256(key,
                               (const uint8_t*)parts.signing_input,
                               parts.signing_input_len,
                               signature,
                               sig_len);
}

VjJwtStatus vj_jwt_validate_rs256(const VjRSAPublicKey* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, "RS256")) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_rs256(key, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

bool vj_jwt_sign_rs256(const VjRSAPrivateKey* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    static const char k_default_header[] = "{\"alg\":\"RS256\",\"typ\":\"JWT\"}";

    if (!key || !key->ready || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = k_default_header;
        header_json_len = sizeof(k_default_header) - 1;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    size_t const sig_len = vj_rsa_modulus_bytes(reinterpret_cast<const VjRSAPublicKey*>(key));
    uint8_t* signature = (uint8_t*)vj_heap_alloc(sig_len);
    if (!signature) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    size_t written_sig = 0;
    bool const signed_ok = vj_rsa_sign_rs256(key, (const uint8_t*)signing, (size_t)n, signature,
                                             sig_len, &written_sig);
    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    if (!signed_ok || written_sig != sig_len) {
        vj_heap_free(signature);
        return false;
    }

    bool const ok =
        vj_jwt_sign_segments(header_json, header_json_len, payload_json, payload_json_len,
                             signature, written_sig, jwt_out, jwt_out_capacity, jwt_out_len);
    vj_heap_free(signature);
    return ok;
}

bool vj_jwt_verify_ps256(const VjRSAPublicKey* key, const char* jwt, size_t jwt_len) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    size_t const sig_len = vj_rsa_modulus_bytes(key);
    if (sig_len == 0 || sig_len > VJ_JWT_MAX_SIG_BYTES) {
        return false;
    }

    uint8_t signature[VJ_JWT_MAX_SIG_BYTES];
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len, signature, sig_len) != sig_len) {
        return false;
    }

    return vj_rsa_verify_ps256(key,
                               (const uint8_t*)parts.signing_input,
                               parts.signing_input_len,
                               signature,
                               sig_len);
}

VjJwtStatus vj_jwt_validate_ps256(const VjRSAPublicKey* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, "PS256")) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_ps256(key, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

bool vj_jwt_sign_ps256(const VjRSAPrivateKey* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    static const char k_default_header[] = "{\"alg\":\"PS256\",\"typ\":\"JWT\"}";

    if (!key || !key->ready || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = k_default_header;
        header_json_len = sizeof(k_default_header) - 1;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    size_t const sig_len = vj_rsa_modulus_bytes(reinterpret_cast<const VjRSAPublicKey*>(key));
    uint8_t* signature = (uint8_t*)vj_heap_alloc(sig_len);
    if (!signature) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    size_t written_sig = 0;
    bool const signed_ok = vj_rsa_sign_ps256(key, (const uint8_t*)signing, (size_t)n, signature,
                                             sig_len, &written_sig);
    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    if (!signed_ok || written_sig != sig_len) {
        vj_heap_free(signature);
        return false;
    }

    bool const ok =
        vj_jwt_sign_segments(header_json, header_json_len, payload_json, payload_json_len,
                             signature, written_sig, jwt_out, jwt_out_capacity, jwt_out_len);
    vj_heap_free(signature);
    return ok;
}

bool vj_jwt_verify_es256(const VjES256Key* key, const char* jwt, size_t jwt_len) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    uint8_t signature[VJ_ES256_SIG_BYTES];
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len,
                            signature, sizeof(signature)) != sizeof(signature)) {
        return false;
    }

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256((const uint8_t*)parts.signing_input, parts.signing_input_len, hash);
    return vj_es256_verify_sha256(key, hash, signature, sizeof(signature));
}

VjJwtStatus vj_jwt_validate_es256(const VjES256Key* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, "ES256")) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_es256(key, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

bool vj_jwt_sign_es256(const VjES256Key* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    static const char k_default_header[] = "{\"alg\":\"ES256\",\"typ\":\"JWT\"}";

    if (!key || !key->ready || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = k_default_header;
        header_json_len = sizeof(k_default_header) - 1;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    uint8_t signature[VJ_ES256_SIG_BYTES];
    size_t sig_len = 0;
    bool const signed_ok = vj_es256_sign_es256(key, (const uint8_t*)signing, (size_t)n, signature,
                                               sizeof(signature), &sig_len);
    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    if (!signed_ok || sig_len != sizeof(signature)) {
        return false;
    }

    return vj_jwt_sign_segments(header_json, header_json_len,
                                payload_json, payload_json_len,
                                signature, sig_len,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

bool vj_jwt_verify_es384(const VjES384Key* key, const char* jwt, size_t jwt_len) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    uint8_t signature[VJ_ES384_SIG_BYTES];
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len,
                            signature, sizeof(signature)) != sizeof(signature)) {
        return false;
    }

    uint8_t hash[VJ_SHA384_DIGEST_SIZE];
    vj_sha384((const uint8_t*)parts.signing_input, parts.signing_input_len, hash);
    return vj_es384_verify_sha384(key, hash, signature, sizeof(signature));
}

VjJwtStatus vj_jwt_validate_es384(const VjES384Key* key,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    if (!key || !key->ready || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, "ES384")) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_es384(key, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

bool vj_jwt_sign_es384(const VjES384Key* key,
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    static const char k_default_header[] = "{\"alg\":\"ES384\",\"typ\":\"JWT\"}";

    if (!key || !key->ready || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = k_default_header;
        header_json_len = sizeof(k_default_header) - 1;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    uint8_t signature[VJ_ES384_SIG_BYTES];
    size_t sig_len = 0;
    bool const signed_ok = vj_es384_sign_es384(key, (const uint8_t*)signing, (size_t)n, signature,
                                               sizeof(signature), &sig_len);
    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    if (!signed_ok || sig_len != sizeof(signature)) {
        return false;
    }

    return vj_jwt_sign_segments(header_json, header_json_len,
                                payload_json, payload_json_len,
                                signature, sig_len,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

#endif /* VJ_USE_MBEDTLS */

#ifdef VJ_USE_LIBSODIUM

#define VJ_HS384_MAC_BYTES 48u
#define VJ_HS512_MAC_BYTES 64u

namespace {

struct VjJwtHmacAlg {
    VjHashAlgorithm hash;
    const char* alg_name;
    size_t mac_bytes;
    const char* default_header;
    size_t default_header_len;
};

} // namespace

static bool vj_jwt_verify_hmac_alg(const VjJwtHmacAlg* alg,
                                   const uint8_t* secret, size_t secret_len,
                                   const char* jwt, size_t jwt_len) {
    if (!alg || !secret || secret_len == 0 || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    uint8_t mac[64];
    if (alg->mac_bytes > sizeof(mac)) {
        return false;
    }
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len, mac, alg->mac_bytes) != alg->mac_bytes) {
        return false;
    }

    uint8_t expected[64];
    if (!vj_hmac(alg->hash, secret, secret_len,
                 (const uint8_t*)parts.signing_input, parts.signing_input_len,
                 expected)) {
        return false;
    }

    return vj_crypto_compare(mac, expected, alg->mac_bytes);
}

static VjJwtStatus vj_jwt_validate_hmac_alg(const VjJwtHmacAlg* alg,
                                            const uint8_t* secret, size_t secret_len,
                                            const char* jwt, size_t jwt_len,
                                            const VjJwtValidationOptions* opts) {
    if (!alg || !secret || secret_len == 0 || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, alg->alg_name)) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_hmac_alg(alg, secret, secret_len, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

static bool vj_jwt_sign_hmac_alg(const VjJwtHmacAlg* alg, // NOLINT(readability-function-size): fixed ABI-shaped signing arguments.
                                 const uint8_t* secret, size_t secret_len,
                                 const char* header_json, size_t header_json_len,
                                 const char* payload_json, size_t payload_json_len,
                                 char* jwt_out, size_t jwt_out_capacity,
                                 size_t* jwt_out_len) {
    if (!alg || !secret || secret_len == 0 || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = alg->default_header;
        header_json_len = alg->default_header_len;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    uint8_t mac[64];
    if (alg->mac_bytes > sizeof(mac)) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }
    if (!vj_hmac(alg->hash, secret, secret_len,
                 (const uint8_t*)signing, (size_t)n, mac)) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    return vj_jwt_sign_segments(header_json, header_json_len,
                                payload_json, payload_json_len,
                                mac, alg->mac_bytes,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

static const VjJwtHmacAlg JWT_HS256 = {
    .hash = VJ_HASH_SHA256,
    .alg_name = "HS256",
    .mac_bytes = VJ_HS256_MAC_BYTES,
    .default_header = "{\"alg\":\"HS256\",\"typ\":\"JWT\"}",
    .default_header_len = sizeof("{\"alg\":\"HS256\",\"typ\":\"JWT\"}") - 1,
};

static const VjJwtHmacAlg JWT_HS384 = {
    .hash = VJ_HASH_SHA384,
    .alg_name = "HS384",
    .mac_bytes = VJ_HS384_MAC_BYTES,
    .default_header = "{\"alg\":\"HS384\",\"typ\":\"JWT\"}",
    .default_header_len = sizeof("{\"alg\":\"HS384\",\"typ\":\"JWT\"}") - 1,
};

static const VjJwtHmacAlg JWT_HS512 = {
    .hash = VJ_HASH_SHA512,
    .alg_name = "HS512",
    .mac_bytes = VJ_HS512_MAC_BYTES,
    .default_header = "{\"alg\":\"HS512\",\"typ\":\"JWT\"}",
    .default_header_len = sizeof("{\"alg\":\"HS512\",\"typ\":\"JWT\"}") - 1,
};

bool vj_jwt_verify_hs256(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len) {
    return vj_jwt_verify_hmac_alg(&JWT_HS256, secret, secret_len, jwt, jwt_len);
}

VjJwtStatus vj_jwt_validate_hs256(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    return vj_jwt_validate_hmac_alg(&JWT_HS256, secret, secret_len, jwt, jwt_len, opts);
}

bool vj_jwt_sign_hs256(const uint8_t* secret, size_t secret_len, // NOLINT(readability-function-size): stable public JWT ABI.
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    return vj_jwt_sign_hmac_alg(&JWT_HS256, secret, secret_len,
                                header_json, header_json_len,
                                payload_json, payload_json_len,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

bool vj_jwt_verify_hs384(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len) {
    return vj_jwt_verify_hmac_alg(&JWT_HS384, secret, secret_len, jwt, jwt_len);
}

VjJwtStatus vj_jwt_validate_hs384(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    return vj_jwt_validate_hmac_alg(&JWT_HS384, secret, secret_len, jwt, jwt_len, opts);
}

bool vj_jwt_sign_hs384(const uint8_t* secret, size_t secret_len, // NOLINT(readability-function-size): stable public JWT ABI.
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    return vj_jwt_sign_hmac_alg(&JWT_HS384, secret, secret_len,
                                header_json, header_json_len,
                                payload_json, payload_json_len,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

bool vj_jwt_verify_hs512(const uint8_t* secret, size_t secret_len,
                         const char* jwt, size_t jwt_len) {
    return vj_jwt_verify_hmac_alg(&JWT_HS512, secret, secret_len, jwt, jwt_len);
}

VjJwtStatus vj_jwt_validate_hs512(const uint8_t* secret, size_t secret_len,
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    return vj_jwt_validate_hmac_alg(&JWT_HS512, secret, secret_len, jwt, jwt_len, opts);
}

bool vj_jwt_sign_hs512(const uint8_t* secret, size_t secret_len, // NOLINT(readability-function-size): stable public JWT ABI.
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    return vj_jwt_sign_hmac_alg(&JWT_HS512, secret, secret_len,
                                header_json, header_json_len,
                                payload_json, payload_json_len,
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

#define VJ_EDDSA_SIG_BYTES VJ_ED25519_SIGNATUREBYTES

bool vj_jwt_verify_eddsa(const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                         const char* jwt, size_t jwt_len) {
    if (!public_key || !jwt || jwt_len == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    uint8_t signature[VJ_EDDSA_SIG_BYTES];
    if (vj_base64url_decode(parts.sig_b64, parts.sig_b64_len,
                            signature, sizeof(signature)) != sizeof(signature)) {
        return false;
    }

    return vj_ed25519_verify(signature,
                             (const uint8_t*)parts.signing_input,
                             parts.signing_input_len,
                             public_key);
}

VjJwtStatus vj_jwt_validate_eddsa(const uint8_t public_key[VJ_ED25519_PUBLICKEYBYTES],
                                  const char* jwt, size_t jwt_len,
                                  const VjJwtValidationOptions* opts) {
    if (!public_key || !jwt || jwt_len == 0) {
        return VJ_JWT_ERR_FORMAT;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return VJ_JWT_ERR_FORMAT;
    }

    if (!vj_jwt_header_alg_is(parts.header_b64, parts.header_b64_len, "EdDSA")) {
        return VJ_JWT_ERR_ALG;
    }

    if (!vj_jwt_verify_eddsa(public_key, jwt, jwt_len)) {
        return VJ_JWT_ERR_SIGNATURE;
    }

    return vj_jwt_validate_payload_claims(parts.payload_b64, parts.payload_b64_len, opts);
}

bool vj_jwt_extract_header_kid_impl(const char* jwt, size_t jwt_len,
                                    char* kid_out, size_t kid_capacity,
                                    size_t* kid_len_out) {
    if (!jwt || jwt_len == 0 || !kid_out || kid_capacity == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }

    char header[VJ_JWT_MAX_HEADER_BYTES];
    size_t header_len = 0;
    if (!vj_jwt_decode_segment(parts.header_b64, parts.header_b64_len,
                               header, sizeof(header), &header_len)) {
        return false;
    }

    const char* value_start = nullptr;
    const char* value_end = nullptr;
    if (!vj_jwt_find_claim(header, header_len, "kid", &value_start, &value_end) ||
        !value_start || !value_end || *value_start != '"') {
        return false;
    }

    const char* raw_start = value_start + 1;
    size_t const raw_len = (size_t)(value_end - raw_start);
    if (raw_len == 0 || raw_len + 1 > kid_capacity ||
        memchr(raw_start, '\\', raw_len) != nullptr) {
        return false;
    }

    memcpy(kid_out, raw_start, raw_len);
    kid_out[raw_len] = '\0';
    if (kid_len_out) {
        *kid_len_out = raw_len;
    }
    return true;
}

bool vj_jwt_extract_payload_impl(const char* jwt, size_t jwt_len,
                                  char* payload_out, size_t payload_capacity,
                                  size_t* payload_len_out) {
    if (!jwt || jwt_len == 0 || !payload_out || payload_capacity == 0) {
        return false;
    }

    VjJwtParts parts;
    if (!vj_jwt_parse_parts(jwt, jwt_len, &parts)) {
        return false;
    }
    return vj_jwt_decode_segment(parts.payload_b64, parts.payload_b64_len,
                                 payload_out, payload_capacity, payload_len_out);
}

bool vj_jwt_sign_eddsa(const uint8_t secret_key[VJ_ED25519_SECRETKEYBYTES],
                       const char* header_json, size_t header_json_len,
                       const char* payload_json, size_t payload_json_len,
                       char* jwt_out, size_t jwt_out_capacity,
                       size_t* jwt_out_len) {
    static const char k_default_header[] = "{\"alg\":\"EdDSA\",\"typ\":\"JWT\"}";

    if (!secret_key || !payload_json || payload_json_len == 0 ||
        !jwt_out || jwt_out_capacity == 0) {
        return false;
    }

    if (!header_json || header_json_len == 0) {
        header_json = k_default_header;
        header_json_len = sizeof(k_default_header) - 1;
    }

    size_t const header_b64_cap = vj_base64url_encode_len(header_json_len);
    size_t const payload_b64_cap = vj_base64url_encode_len(payload_json_len);
    if (header_b64_cap == 0 || payload_b64_cap == 0) {
        return false;
    }

    char* signing = (char*)vj_heap_alloc(header_b64_cap + 1 + payload_b64_cap + 1);
    char* header_b64 = (char*)vj_heap_alloc(header_b64_cap);
    char* payload_b64 = (char*)vj_heap_alloc(payload_b64_cap);
    if (!signing || !header_b64 || !payload_b64) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    if (vj_base64url_encode((const uint8_t*)header_json, header_json_len,
                            header_b64, header_b64_cap) == 0 ||
        vj_base64url_encode((const uint8_t*)payload_json, payload_json_len,
                            payload_b64, payload_b64_cap) == 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    int const n = snprintf(signing, header_b64_cap + 1 + payload_b64_cap + 1, "%s.%s", header_b64,
                           payload_b64);
    if (n <= 0) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    uint8_t signature[VJ_EDDSA_SIG_BYTES];
    if (!vj_ed25519_sign(signature,
                         (const uint8_t*)signing, (size_t)n,
                         secret_key)) {
        vj_heap_free(signing);
        vj_heap_free(header_b64);
        vj_heap_free(payload_b64);
        return false;
    }

    vj_heap_free(signing);
    vj_heap_free(header_b64);
    vj_heap_free(payload_b64);

    return vj_jwt_sign_segments(header_json, header_json_len,
                                payload_json, payload_json_len,
                                signature, sizeof(signature),
                                jwt_out, jwt_out_capacity, jwt_out_len);
}

#endif /* VJ_USE_LIBSODIUM */

} // namespace vj::stdlib

#undef vj_jwt_verify_rs256
#undef vj_jwt_validate_rs256
#undef vj_jwt_sign_rs256
#undef vj_jwt_verify_ps256
#undef vj_jwt_validate_ps256
#undef vj_jwt_sign_ps256
#undef vj_jwt_verify_es256
#undef vj_jwt_validate_es256
#undef vj_jwt_sign_es256
#undef vj_jwt_verify_es384
#undef vj_jwt_validate_es384
#undef vj_jwt_sign_es384
#undef vj_jwt_verify_hs256
#undef vj_jwt_validate_hs256
#undef vj_jwt_sign_hs256
#undef vj_jwt_verify_hs384
#undef vj_jwt_validate_hs384
#undef vj_jwt_sign_hs384
#undef vj_jwt_verify_hs512
#undef vj_jwt_validate_hs512
#undef vj_jwt_sign_hs512
#undef vj_jwt_verify_eddsa
#undef vj_jwt_validate_eddsa
#undef vj_jwt_sign_eddsa
