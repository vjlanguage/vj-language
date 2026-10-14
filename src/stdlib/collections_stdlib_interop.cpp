#include "vj/collections_stdlib_impl.hpp"

#define VJ_COLLECTIONS_INTEROP(name) \
    VjValue name(int arg_count, VjValue* args) { \
        return vj::stdlib::name##_impl(arg_count, args); \
    }
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_new)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_push)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_pop)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_get)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_set)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_length)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_contains)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_index_of)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_reverse)
VJ_COLLECTIONS_INTEROP(vj_stdlib_list_slice)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_new)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_add)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_remove)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_contains)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_size)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_union)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_intersection)
VJ_COLLECTIONS_INTEROP(vj_stdlib_set_difference)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_new)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_set)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_get)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_has)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_delete)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_size)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_keys)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_values)
VJ_COLLECTIONS_INTEROP(vj_stdlib_map_entries)
#undef VJ_COLLECTIONS_INTEROP
