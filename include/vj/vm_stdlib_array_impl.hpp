#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

VJ_API void vj_vm_stdlib_register_array_impl(VjVM* vm);
bool vj_vm_is_canonical_array_length_impl(const VjNative* target);
bool vj_vm_is_canonical_array_reserve_impl(const VjNative* target);

}  // namespace vj::vm
