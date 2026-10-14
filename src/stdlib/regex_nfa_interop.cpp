#include "vj/regex_stdlib_impl.hpp"

#if defined(VJ_NATIVE_REGEX_ABI) || defined(VJ_NATIVE_REGEX_ENGINE_ONLY)
#define vj_regex_compile vj_regex_engine_compile
#define vj_regex_error vj_regex_engine_error
#define vj_regex_free vj_regex_engine_free
#define vj_regex_test vj_regex_engine_test
#define vj_regex_match vj_regex_engine_match
#define vj_regex_replace vj_regex_engine_replace
#define vj_regex_replace_all vj_regex_engine_replace_all
#endif

#if !defined(VJ_USE_RE2) && (!defined(VJ_NATIVE_REGEX_ABI) || defined(VJ_NATIVE_REGEX_ENGINE_ONLY))

VjRegex* vj_regex_compile(const char* pattern, uint32_t flags) {
    return vj::stdlib::vj_regex_compile_impl(pattern, flags);
}
void vj_regex_free(VjRegex* regex) {
    vj::stdlib::vj_regex_free_impl(regex);
}
const char* vj_regex_error(const VjRegex* regex) {
    return vj::stdlib::vj_regex_error_impl(regex);
}
bool vj_regex_test(const VjRegex* regex, const char* str) {
    return vj::stdlib::vj_regex_test_impl(regex, str);
}
bool vj_regex_match(const VjRegex* regex, const char* str, VjMatch* match) {
    return vj::stdlib::vj_regex_match_impl(regex, str, match);
}
#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)
VjArray* vj_regex_find_all(const VjRegex* regex, const char* str) {
    return vj::stdlib::vj_regex_find_all_impl(regex, str);
}
#endif
char* vj_regex_replace(const VjRegex* regex, const char* str, const char* replacement) {
    return vj::stdlib::vj_regex_replace_impl(regex, str, replacement);
}
char* vj_regex_replace_all(const VjRegex* regex, const char* str, const char* replacement) {
    return vj::stdlib::vj_regex_replace_all_impl(regex, str, replacement);
}
#if !defined(VJ_NATIVE_REGEX_ABI) && !defined(VJ_NATIVE_REGEX_ENGINE_ONLY)
VjArray* vj_regex_split(const VjRegex* regex, const char* str) {
    return vj::stdlib::vj_regex_split_impl(regex, str);
}
#endif

#endif

#if defined(VJ_NATIVE_REGEX_ABI) || defined(VJ_NATIVE_REGEX_ENGINE_ONLY)
#undef vj_regex_compile
#undef vj_regex_error
#undef vj_regex_free
#undef vj_regex_test
#undef vj_regex_match
#undef vj_regex_replace
#undef vj_regex_replace_all
#endif
