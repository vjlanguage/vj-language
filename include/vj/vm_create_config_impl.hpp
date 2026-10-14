#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

VjVM* vj_vm_create_with_config_impl(VjVMConfig* config);

} // namespace vj::vm
