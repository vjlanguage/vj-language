#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

bool vj_vm_register_native_impl(VjVM* vm, const char* name, VjNativeFn* function, int arity);
bool vj_vm_register_native_ex_impl(VjVM* vm, const char* name,
                                   VjNativeFn* function, int arity,
                                   bool may_suspend);

} // namespace vj::vm
