#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_vm_release_returned_value_impl(VjVM* vm, VjValue value);

}  // namespace vj::vm
