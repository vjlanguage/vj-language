#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

bool vj_vm_define_global_impl(VjVM* vm, const char* name, VjValue value);
bool vj_vm_get_global_impl(VjVM* vm, const char* name, VjValue* value);
bool vj_vm_set_global_impl(VjVM* vm, const char* name, VjValue value);

} // namespace vj::vm
