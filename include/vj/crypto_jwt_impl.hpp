#pragma once

#include "vj/crypto.hpp"

namespace vj::stdlib {

#if defined(VJ_USE_MBEDTLS)
bool vj_jwt_verify_rs256_impl(const VjRSAPublicKey* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_rs256_impl(const VjRSAPublicKey* key, const char* jwt,
                                       size_t jwt_len, const VjJwtValidationOptions* opts);
bool vj_jwt_sign_rs256_impl(const VjRSAPrivateKey* key, const char* header_json,
                            size_t header_json_len, const char* payload_json,
                            size_t payload_json_len, char* jwt_out,
                            size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_ps256_impl(const VjRSAPublicKey* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_ps256_impl(const VjRSAPublicKey* key, const char* jwt,
                                       size_t jwt_len, const VjJwtValidationOptions* opts);
bool vj_jwt_sign_ps256_impl(const VjRSAPrivateKey* key, const char* header_json,
                            size_t header_json_len, const char* payload_json,
                            size_t payload_json_len, char* jwt_out,
                            size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_es256_impl(const VjES256Key* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_es256_impl(const VjES256Key* key, const char* jwt,
                                       size_t jwt_len, const VjJwtValidationOptions* opts);
bool vj_jwt_sign_es256_impl(const VjES256Key* key, const char* header_json,
                            size_t header_json_len, const char* payload_json,
                            size_t payload_json_len, char* jwt_out,
                            size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_es384_impl(const VjES384Key* key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_es384_impl(const VjES384Key* key, const char* jwt,
                                       size_t jwt_len, const VjJwtValidationOptions* opts);
bool vj_jwt_sign_es384_impl(const VjES384Key* key, const char* header_json,
                            size_t header_json_len, const char* payload_json,
                            size_t payload_json_len, char* jwt_out,
                            size_t jwt_out_capacity, size_t* jwt_out_len);
#endif

#if defined(VJ_USE_LIBSODIUM)
bool vj_jwt_verify_hs256_impl(const uint8_t* secret, size_t secret_len,
                              const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_hs256_impl(const uint8_t* secret, size_t secret_len,
                                       const char* jwt, size_t jwt_len,
                                       const VjJwtValidationOptions* opts);
bool vj_jwt_sign_hs256_impl(const uint8_t* secret, size_t secret_len,
                            const char* header_json, size_t header_json_len,
                            const char* payload_json, size_t payload_json_len,
                            char* jwt_out, size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_hs384_impl(const uint8_t* secret, size_t secret_len,
                              const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_hs384_impl(const uint8_t* secret, size_t secret_len,
                                       const char* jwt, size_t jwt_len,
                                       const VjJwtValidationOptions* opts);
bool vj_jwt_sign_hs384_impl(const uint8_t* secret, size_t secret_len,
                            const char* header_json, size_t header_json_len,
                            const char* payload_json, size_t payload_json_len,
                            char* jwt_out, size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_hs512_impl(const uint8_t* secret, size_t secret_len,
                              const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_hs512_impl(const uint8_t* secret, size_t secret_len,
                                       const char* jwt, size_t jwt_len,
                                       const VjJwtValidationOptions* opts);
bool vj_jwt_sign_hs512_impl(const uint8_t* secret, size_t secret_len,
                            const char* header_json, size_t header_json_len,
                            const char* payload_json, size_t payload_json_len,
                            char* jwt_out, size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_verify_eddsa_impl(const uint8_t* public_key, const char* jwt, size_t jwt_len);
VjJwtStatus vj_jwt_validate_eddsa_impl(const uint8_t* public_key, const char* jwt,
                                       size_t jwt_len, const VjJwtValidationOptions* opts);
bool vj_jwt_sign_eddsa_impl(const uint8_t* secret_key, const char* header_json,
                            size_t header_json_len, const char* payload_json,
                            size_t payload_json_len, char* jwt_out,
                            size_t jwt_out_capacity, size_t* jwt_out_len);
bool vj_jwt_extract_header_kid_impl(const char* jwt, size_t jwt_len,
                                    char* kid_out, size_t kid_capacity,
                                    size_t* kid_len_out);
bool vj_jwt_extract_payload_impl(const char* jwt, size_t jwt_len,
                                  char* payload_out, size_t payload_capacity,
                                  size_t* payload_len_out);
#endif

} // namespace vj::stdlib
