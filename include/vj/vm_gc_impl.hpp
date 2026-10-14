#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_vm_collect_garbage_impl(VjVM* vm);
void vj_vm_maybe_collect_garbage_impl(VjVM* vm);
void vj_vm_gc_enable_impl(VjVM* vm, bool enabled);

}  // namespace vj::vm
