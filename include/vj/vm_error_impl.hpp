#pragma once

#include <cstdarg>

#include "vj/vm.hpp"

namespace vj::vm {

VjResult vj_vm_get_error_impl(VjVM* vm);
const char* vj_vm_get_error_message_impl(VjVM* vm);
void vj_vm_clear_error_impl(VjVM* vm);
void vj_vm_runtime_error_v_impl(VjVM* vm, VjResult code, const char* format, va_list args);
void vj_vm_runtime_error_impl(VjVM* vm, VjResult code, const char* format, ...);

} // namespace vj::vm
