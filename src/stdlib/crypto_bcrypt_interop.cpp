#include "vj/crypto_bcrypt_impl.hpp"

#define VJ_BCRYPT_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }

VJ_BCRYPT_FACADE(bool, vj_bcrypt_is_hash, (const char* hash), (hash))
VJ_BCRYPT_FACADE(bool, vj_bcrypt_hash_password, (const char* password, int work_factor, char hash[VJ_BCRYPT_HASH_SIZE]), (password, work_factor, hash))
VJ_BCRYPT_FACADE(bool, vj_bcrypt_verify_password, (const char* password, const char* hash), (password, hash))

#undef VJ_BCRYPT_FACADE
