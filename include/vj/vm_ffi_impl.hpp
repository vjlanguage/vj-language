#pragma once

#include "vj/vm.hpp"
#include "vj/ffi.hpp"

namespace vj::vm {

FFIContext* vj_vm_get_ffi_impl(VjVM* vm);
VjResult vj_vm_load_library_impl(VjVM* vm, const char* path, const char* prefix);
VjResult vj_vm_bind_function_impl(VjVM* vm, const char* lib_path,
                                  const char* func_name, const char* signature,
                                  const char* vj_name);

}  // namespace vj::vm
