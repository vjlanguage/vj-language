#pragma once

#include "vj/array_lib.hpp"

namespace vj::stdlib {

#define VJ_ARRAY_IMPL_DECL(name) VjValue name##_impl(VjVM* vm, VjValue* args, int arg_count);
VJ_ARRAY_IMPL_DECL(vj_array_length)
VJ_ARRAY_IMPL_DECL(vj_array_lib_push)
VJ_ARRAY_IMPL_DECL(vj_array_lib_pop)
VJ_ARRAY_IMPL_DECL(vj_array_shift)
VJ_ARRAY_IMPL_DECL(vj_array_unshift)
VJ_ARRAY_IMPL_DECL(vj_array_slice)
VJ_ARRAY_IMPL_DECL(vj_array_concat)
VJ_ARRAY_IMPL_DECL(vj_array_indexOf)
VJ_ARRAY_IMPL_DECL(vj_array_contains)
VJ_ARRAY_IMPL_DECL(vj_array_reverse)
VJ_ARRAY_IMPL_DECL(vj_array_sort)
VJ_ARRAY_IMPL_DECL(vj_array_map)
VJ_ARRAY_IMPL_DECL(vj_array_filter)
VJ_ARRAY_IMPL_DECL(vj_array_reduce)
VJ_ARRAY_IMPL_DECL(vj_array_forEach)
VJ_ARRAY_IMPL_DECL(vj_array_find)
VJ_ARRAY_IMPL_DECL(vj_array_fill)
VJ_ARRAY_IMPL_DECL(vj_array_create)
#undef VJ_ARRAY_IMPL_DECL

} // namespace vj::stdlib
