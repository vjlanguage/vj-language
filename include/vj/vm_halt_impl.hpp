#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_vm_request_halt_impl(VjVM* vm);
bool vj_vm_is_halt_requested_impl(const VjVM* vm);

} // namespace vj::vm
