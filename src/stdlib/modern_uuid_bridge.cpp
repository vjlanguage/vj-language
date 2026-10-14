/**
 * @file modern_uuid_bridge.cpp
 * @brief VJ-facing ID generation via gershnik/modern-uuid (nanoid, UUID v4).
 */

#include "../utils/vj_alloc.hpp"
#include "vj/modern_uuid_impl.hpp"

#include <cstring>
#include <modern-uuid/nanoid.h>
#include <modern-uuid/uuid.h>
#include <string>

#define vj_nanoid_generate vj_nanoid_generate_impl
#define vj_uuid_v4_generate vj_uuid_v4_generate_impl
#define vj_random_uuid vj_random_uuid_impl

namespace vj::stdlib {

static char* vj_copy_std_string(const std::string& value) {
    if (value.empty()) {
        char* empty = static_cast<char*>(vj_heap_alloc(1));
        if (empty) {
            empty[0] = '\0';
        }
        return empty;
    }
    char* out = static_cast<char*>(vj_heap_alloc(value.size() + 1));
    if (!out) {
        return nullptr;
    }
    std::memcpy(out, value.data(), value.size());
    out[value.size()] = '\0';
    return out;
}

char* vj_nanoid_generate(void) {
    const muuid::nanoid id = muuid::nanoid::generate();
    return vj_copy_std_string(id.to_string());
}

char* vj_uuid_v4_generate(void) {
    const muuid::uuid id = muuid::uuid::generate_random();
    return vj_copy_std_string(id.to_string(muuid::uuid::lowercase));
}

void vj_random_uuid(char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size < 37) {
        return;
    }

    char* generated = vj_uuid_v4_generate();
    if (!generated) {
        buffer[0] = '\0';
        return;
    }

    const size_t len = std::strlen(generated);
    if (len + 1 > buffer_size) {
        vj_heap_free(generated);
        buffer[0] = '\0';
        return;
    }

    std::memcpy(buffer, generated, len + 1);
    vj_heap_free(generated);
}

} // namespace vj::stdlib

#undef vj_nanoid_generate
#undef vj_uuid_v4_generate
#undef vj_random_uuid
