#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

VjResult vj_vm_run_impl(VjVM* vm);
VjResult vj_vm_step_impl(VjVM* vm);
void vj_vm_complete_startup_execution_impl(VjVM* vm);

} // namespace vj::vm
