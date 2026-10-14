/**
 * @file crypto_bcrypt.cpp
 * @brief bcrypt password hashing via vendored libbcrypt (OpenWall blowfish)
 */

#include "vj/crypto.hpp"
#include "vj/crypto_bcrypt_impl.hpp"

#include "../../third_party/vendor/libbcrypt/bcrypt.h"

#include <cstring>

#define vj_bcrypt_is_hash vj_bcrypt_is_hash_impl
#define vj_bcrypt_hash_password vj_bcrypt_hash_password_impl
#define vj_bcrypt_verify_password vj_bcrypt_verify_password_impl

namespace vj::stdlib {

bool vj_bcrypt_is_hash(const char* hash) {
    if (!hash) {
        return false;
    }
    if (hash[0] != '$' || hash[1] != '2') {
        return false;
    }
    const char variant = hash[2];
    return (variant == 'a' || variant == 'b' || variant == 'y') && hash[3] == '$';
}

bool vj_bcrypt_hash_password(const char* password, int work_factor, char hash[VJ_BCRYPT_HASH_SIZE]) {
    if (!password || !hash) {
        return false;
    }

    char salt[BCRYPT_HASHSIZE];
    if (bcrypt_gensalt(work_factor, salt) != 0) {
        return false;
    }
    if (bcrypt_hashpw(password, salt, hash) != 0) {
        return false;
    }
    return vj_bcrypt_is_hash(hash);
}

bool vj_bcrypt_verify_password(const char* password, const char* hash) {
    if (!password || !hash || !vj_bcrypt_is_hash(hash)) {
        return false;
    }
    return bcrypt_checkpw(password, hash) == 0;
}

} // namespace vj::stdlib

#undef vj_bcrypt_is_hash
#undef vj_bcrypt_hash_password
#undef vj_bcrypt_verify_password
