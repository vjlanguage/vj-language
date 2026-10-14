#pragma once

#include "vj/crypto.hpp"

namespace vj::stdlib {

char* vj_nanoid_generate_impl(void);
char* vj_uuid_v4_generate_impl(void);
void vj_random_uuid_impl(char* buffer, size_t buffer_size);

} // namespace vj::stdlib
