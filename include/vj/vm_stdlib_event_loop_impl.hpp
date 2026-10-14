#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_stdlib_register_event_loop_impl(VjVM* vm);
void vj_stdlib_event_loop_mark_roots_impl(VjVM* owner_vm,
                                         void (*mark_value)(VjValue));

} // namespace vj::vm
