#pragma once

#include "vj/value.hpp"

namespace vj::vm {

VjFunction* vj_function_new_impl(void);
VjFunction* vj_function_new_variadic_impl(uint8_t min_arity);
void vj_function_set_variadic_impl(VjFunction* fn, uint8_t min_arity);
void vj_function_set_native_entry_impl(VjFunction* fn, VjNativeTierEntry entry);
void vj_function_apply_bytecode_signature_impl(VjFunction* fn, const BCFuncDef* def);
VjClosure* vj_closure_new_impl(VjFunction* function);
VjUpvalue* vj_upvalue_new_impl(VjValue* slot);
VjNative* vj_native_new_impl(const char* name, int arity, VjNativeFn* function);

} // namespace vj::vm
