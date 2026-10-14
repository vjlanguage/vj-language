#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

VjResult vj_vm_call_impl(VjVM* vm, const char* name, VjValue* args, int arg_count,
                         VjValue* result);

} // namespace vj::vm
