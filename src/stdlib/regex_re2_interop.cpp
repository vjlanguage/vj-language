#include "vj/regex_stdlib_impl.hpp"

#ifdef VJ_USE_RE2

#define VJ_REGEX_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_REGEX_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_REGEX_FACADE(VjRegex*, vj_regex_compile, (const char* pattern, uint32_t flags), (pattern, flags))
VJ_REGEX_VOID_FACADE(vj_regex_free, (VjRegex* regex), (regex))
VJ_REGEX_FACADE(const char*, vj_regex_error, (const VjRegex* regex), (regex))
VJ_REGEX_FACADE(bool, vj_regex_test, (const VjRegex* regex, const char* str), (regex, str))
VJ_REGEX_FACADE(bool, vj_regex_match, (const VjRegex* regex, const char* str, VjMatch* match), (regex, str, match))
VJ_REGEX_FACADE(VjArray*, vj_regex_find_all, (const VjRegex* regex, const char* str), (regex, str))
VJ_REGEX_FACADE(char*, vj_regex_replace, (const VjRegex* regex, const char* str, const char* replacement), (regex, str, replacement))
VJ_REGEX_FACADE(char*, vj_regex_replace_all, (const VjRegex* regex, const char* str, const char* replacement), (regex, str, replacement))
VJ_REGEX_FACADE(VjArray*, vj_regex_split, (const VjRegex* regex, const char* str), (regex, str))

#undef VJ_REGEX_FACADE
#undef VJ_REGEX_VOID_FACADE

#endif
