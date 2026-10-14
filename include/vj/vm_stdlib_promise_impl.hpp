#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_stdlib_register_promise_impl(VjVM* vm);
void vj_stdlib_promise_mark_roots_impl(VjVM* vm, void (*mark_value)(VjValue));

} // namespace vj::vm
