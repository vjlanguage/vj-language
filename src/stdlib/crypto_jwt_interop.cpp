#include "vj/crypto_jwt_impl.hpp"

#define VJ_JWT_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }

#if defined(VJ_USE_MBEDTLS)
VJ_JWT_FACADE(bool, vj_jwt_verify_rs256,
              (const VjRSAPublicKey* key, const char* jwt, size_t jwt_len),
              (key, jwt, jwt_len))
VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_rs256,
              (const VjRSAPublicKey* key, const char* jwt, size_t jwt_len,
               const VjJwtValidationOptions* opts), (key, jwt, jwt_len, opts))
VJ_JWT_FACADE(bool, vj_jwt_sign_rs256,
              (const VjRSAPrivateKey* key, const char* header_json, size_t header_json_len,
               const char* payload_json, size_t payload_json_len, char* jwt_out,
               size_t jwt_out_capacity, size_t* jwt_out_len),
              (key, header_json, header_json_len, payload_json, payload_json_len,
               jwt_out, jwt_out_capacity, jwt_out_len))
VJ_JWT_FACADE(bool, vj_jwt_verify_ps256,
              (const VjRSAPublicKey* key, const char* jwt, size_t jwt_len),
              (key, jwt, jwt_len))
VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_ps256,
              (const VjRSAPublicKey* key, const char* jwt, size_t jwt_len,
               const VjJwtValidationOptions* opts), (key, jwt, jwt_len, opts))
VJ_JWT_FACADE(bool, vj_jwt_sign_ps256,
              (const VjRSAPrivateKey* key, const char* header_json, size_t header_json_len,
               const char* payload_json, size_t payload_json_len, char* jwt_out,
               size_t jwt_out_capacity, size_t* jwt_out_len),
              (key, header_json, header_json_len, payload_json, payload_json_len,
               jwt_out, jwt_out_capacity, jwt_out_len))
VJ_JWT_FACADE(bool, vj_jwt_verify_es256,
              (const VjES256Key* key, const char* jwt, size_t jwt_len),
              (key, jwt, jwt_len))
VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_es256,
              (const VjES256Key* key, const char* jwt, size_t jwt_len,
               const VjJwtValidationOptions* opts), (key, jwt, jwt_len, opts))
VJ_JWT_FACADE(bool, vj_jwt_sign_es256,
              (const VjES256Key* key, const char* header_json, size_t header_json_len,
               const char* payload_json, size_t payload_json_len, char* jwt_out,
               size_t jwt_out_capacity, size_t* jwt_out_len),
              (key, header_json, header_json_len, payload_json, payload_json_len,
               jwt_out, jwt_out_capacity, jwt_out_len))
VJ_JWT_FACADE(bool, vj_jwt_verify_es384,
              (const VjES384Key* key, const char* jwt, size_t jwt_len),
              (key, jwt, jwt_len))
VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_es384,
              (const VjES384Key* key, const char* jwt, size_t jwt_len,
               const VjJwtValidationOptions* opts), (key, jwt, jwt_len, opts))
VJ_JWT_FACADE(bool, vj_jwt_sign_es384,
              (const VjES384Key* key, const char* header_json, size_t header_json_len,
               const char* payload_json, size_t payload_json_len, char* jwt_out,
               size_t jwt_out_capacity, size_t* jwt_out_len),
              (key, header_json, header_json_len, payload_json, payload_json_len,
               jwt_out, jwt_out_capacity, jwt_out_len))
#endif

#if defined(VJ_USE_LIBSODIUM)
#define VJ_JWT_HMAC_FACADE(name) \
    VJ_JWT_FACADE(bool, vj_jwt_verify_##name, \
                  (const uint8_t* secret, size_t secret_len, const char* jwt, size_t jwt_len), \
                  (secret, secret_len, jwt, jwt_len)) \
    VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_##name, \
                  (const uint8_t* secret, size_t secret_len, const char* jwt, size_t jwt_len, \
                   const VjJwtValidationOptions* opts), (secret, secret_len, jwt, jwt_len, opts)) \
    VJ_JWT_FACADE(bool, vj_jwt_sign_##name, \
                  (const uint8_t* secret, size_t secret_len, const char* header_json, \
                   size_t header_json_len, const char* payload_json, size_t payload_json_len, \
                   char* jwt_out, size_t jwt_out_capacity, size_t* jwt_out_len), \
                  (secret, secret_len, header_json, header_json_len, payload_json, \
                   payload_json_len, jwt_out, jwt_out_capacity, jwt_out_len))

VJ_JWT_HMAC_FACADE(hs256)
VJ_JWT_HMAC_FACADE(hs384)
VJ_JWT_HMAC_FACADE(hs512)

VJ_JWT_FACADE(bool, vj_jwt_verify_eddsa,
              (const uint8_t* public_key, const char* jwt, size_t jwt_len),
              (public_key, jwt, jwt_len))
VJ_JWT_FACADE(VjJwtStatus, vj_jwt_validate_eddsa,
              (const uint8_t* public_key, const char* jwt, size_t jwt_len,
               const VjJwtValidationOptions* opts), (public_key, jwt, jwt_len, opts))
VJ_JWT_FACADE(bool, vj_jwt_sign_eddsa,
              (const uint8_t* secret_key, const char* header_json, size_t header_json_len,
               const char* payload_json, size_t payload_json_len, char* jwt_out,
               size_t jwt_out_capacity, size_t* jwt_out_len),
              (secret_key, header_json, header_json_len, payload_json, payload_json_len,
               jwt_out, jwt_out_capacity, jwt_out_len))

#undef VJ_JWT_HMAC_FACADE
#endif

#undef VJ_JWT_FACADE
