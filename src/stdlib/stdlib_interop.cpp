#include "vj/stdlib_impl.hpp"

#define VJ_STDLIB_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_STDLIB_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_STDLIB_FACADE(VjValue, vj_builtin_print,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_println,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_type,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_len,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_str,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_int,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_float,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_bool,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_assert,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))
VJ_STDLIB_FACADE(VjValue, vj_builtin_error,
                 (VjVM* vm, VjValue* args, int arg_count), (vm, args, arg_count))

VJ_STDLIB_VOID_FACADE(vj_stdlib_set_vm, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(VjVM*, vj_stdlib_get_vm, (void), ())
VJ_STDLIB_FACADE(bool, vj_register_native,
                 (VjVM* vm, const VjNativeDesc* desc), (vm, desc))
VJ_STDLIB_FACADE(int, vj_register_natives,
                 (VjVM* vm, const VjNativeDesc* descs), (vm, descs))
VJ_STDLIB_FACADE(bool, vj_stdlib_init, (VjVM* vm), (vm))
VJ_STDLIB_VOID_FACADE(vj_stdlib_shutdown, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(bool, vj_stdlib_register_string, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(bool, vj_stdlib_register_array, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(bool, vj_stdlib_register_math, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(bool, vj_stdlib_register_io, (VjVM* vm), (vm))
VJ_STDLIB_FACADE(bool, vj_stdlib_register_time, (VjVM* vm), (vm))

#undef VJ_STDLIB_FACADE
#undef VJ_STDLIB_VOID_FACADE
