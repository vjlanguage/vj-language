#include "vj/modern_uuid_impl.hpp"

#define VJ_UUID_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_UUID_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_UUID_FACADE(char*, vj_nanoid_generate, (void), ())
VJ_UUID_FACADE(char*, vj_uuid_v4_generate, (void), ())
VJ_UUID_VOID_FACADE(vj_random_uuid, (char* buffer, size_t buffer_size), (buffer, buffer_size))

#undef VJ_UUID_FACADE
#undef VJ_UUID_VOID_FACADE
