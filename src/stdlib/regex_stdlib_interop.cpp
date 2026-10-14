#include "vj/regex.hpp"
#include "vj/regex_stdlib_impl.hpp"

#ifndef VJ_NATIVE_REGEX_ABI

VjValue vj_stdlib_regex_new(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_new_impl(vm, args, count);
}
VjValue vj_stdlib_regex_test(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_test_impl(vm, args, count);
}
VjValue vj_stdlib_regex_free(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_free_impl(vm, args, count);
}
VjValue vj_stdlib_regex_match(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_match_impl(vm, args, count);
}
VjValue vj_stdlib_regex_find_all(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_find_all_impl(vm, args, count);
}
VjValue vj_stdlib_regex_replace(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_replace_impl(vm, args, count);
}
VjValue vj_stdlib_regex_replace_all(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_replace_all_impl(vm, args, count);
}
VjValue vj_stdlib_regex_split(VjVM* vm, VjValue* args, int count) {
    return vj::stdlib::vj_stdlib_regex_split_impl(vm, args, count);
}
void vj_stdlib_regex_cleanup(void) {
    vj::stdlib::vj_stdlib_regex_cleanup_impl();
}

#endif
