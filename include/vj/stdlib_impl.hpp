#pragma once

#include "vj/stdlib.hpp"

namespace vj::stdlib {

VjValue vj_builtin_print_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_println_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_type_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_len_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_str_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_int_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_float_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_bool_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_assert_impl(VjVM* vm, VjValue* args, int arg_count);
VjValue vj_builtin_error_impl(VjVM* vm, VjValue* args, int arg_count);

void vj_stdlib_set_vm_impl(VjVM* vm);
VjVM* vj_stdlib_get_vm_impl(void);
bool vj_register_native_impl(VjVM* vm, const VjNativeDesc* desc);
int vj_register_natives_impl(VjVM* vm, const VjNativeDesc* descs);
bool vj_stdlib_init_impl(VjVM* vm);
void vj_stdlib_shutdown_impl(VjVM* vm);
bool vj_stdlib_register_string_impl(VjVM* vm);
bool vj_stdlib_register_array_impl(VjVM* vm);
bool vj_stdlib_register_math_impl(VjVM* vm);
bool vj_stdlib_register_io_impl(VjVM* vm);
bool vj_stdlib_register_time_impl(VjVM* vm);

} // namespace vj::stdlib
