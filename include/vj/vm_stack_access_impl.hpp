#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

bool vj_vm_push_impl(VjVM* vm, VjValue value);
VjValue vj_vm_pop_impl(VjVM* vm);
VjValue vj_vm_peek_impl(VjVM* vm, size_t distance);

} // namespace vj::vm
