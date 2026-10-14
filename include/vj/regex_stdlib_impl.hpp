#pragma once

#include "vj/regex.hpp"

namespace vj::stdlib {

VjRegex* vj_regex_compile_impl(const char* pattern, uint32_t flags);
void vj_regex_free_impl(VjRegex* regex);
const char* vj_regex_error_impl(const VjRegex* regex);
bool vj_regex_test_impl(const VjRegex* regex, const char* str);
bool vj_regex_match_impl(const VjRegex* regex, const char* str, VjMatch* match);
VjArray* vj_regex_find_all_impl(const VjRegex* regex, const char* str);
char* vj_regex_replace_impl(const VjRegex* regex, const char* str, const char* replacement);
char* vj_regex_replace_all_impl(const VjRegex* regex, const char* str, const char* replacement);
VjArray* vj_regex_split_impl(const VjRegex* regex, const char* str);

VjValue vj_stdlib_regex_new_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_test_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_free_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_match_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_find_all_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_replace_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_replace_all_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_stdlib_regex_split_impl(VjVM* vm, VjValue* args, int arg_count);
void vj_stdlib_regex_cleanup_impl(void);

} // namespace vj::stdlib
