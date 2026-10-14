#pragma once

#include "vj/crypto.hpp"

namespace vj::stdlib {

bool vj_bcrypt_is_hash_impl(const char* hash);
bool vj_bcrypt_hash_password_impl(const char* password, int work_factor, char hash[VJ_BCRYPT_HASH_SIZE]);
bool vj_bcrypt_verify_password_impl(const char* password, const char* hash);

} // namespace vj::stdlib
