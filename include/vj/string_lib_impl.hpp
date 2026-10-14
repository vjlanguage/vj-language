#pragma once

#include "vj/string_lib.hpp"

namespace vj::stdlib {

#define VJ_STRING_IMPL_DECL(name) VjValue name##_impl(VjVM* vm, VjValue* args, int arg_count);
VJ_STRING_IMPL_DECL(vj_string_length)
VJ_STRING_IMPL_DECL(vj_string_upper)
VJ_STRING_IMPL_DECL(vj_string_lower)
VJ_STRING_IMPL_DECL(vj_string_normalize)
VJ_STRING_IMPL_DECL(vj_string_trim)
VJ_STRING_IMPL_DECL(vj_string_split)
VJ_STRING_IMPL_DECL(vj_string_join)
VJ_STRING_IMPL_DECL(vj_string_substring)
VJ_STRING_IMPL_DECL(vj_string_indexOf)
VJ_STRING_IMPL_DECL(vj_string_contains)
VJ_STRING_IMPL_DECL(vj_string_startsWith)
VJ_STRING_IMPL_DECL(vj_string_endsWith)
VJ_STRING_IMPL_DECL(vj_string_replace)
VJ_STRING_IMPL_DECL(vj_string_repeat)
VJ_STRING_IMPL_DECL(vj_string_reverse)
VJ_STRING_IMPL_DECL(vj_string_charAt)
VJ_STRING_IMPL_DECL(vj_string_format)
#undef VJ_STRING_IMPL_DECL

} // namespace vj::stdlib
