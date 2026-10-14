#pragma once

#include "vj/vm.hpp"

namespace vj::vm { VJ_API void vj_vm_stdlib_register_string_impl(VjVM* vm); }
namespace vj::vm { VjString* vj_vm_cached_int_string_impl(VjVM* vm, int64_t value); }
namespace vj::vm { bool vj_vm_has_canonical_concat_impl(VjVM* vm); }
namespace vj::vm {
bool vj_vm_is_canonical_lowercase_impl(const VjNative* target);
// Internal optimizing primitive. False leaves result untouched and requires
// the original calls; true completes comparison without allocation or VM entry.
bool vj_vm_try_lowercase_equal_impl(const VjNative* left_target,
                                  const VjNative* right_target,
                                  VjValue left, VjValue right, VjValue* result);
}
