#pragma once

#include <cstdarg>

#include "vj/vm.hpp"

namespace vj::vm {

// VJ_RESULT_EXCEPTION is a non-local control transfer, not a completed call
// or a terminal runtime error. Preserve the handler state while native
// activations unwind; only its owning interpreter invocation consumes it.
inline bool exception_transfer_pending(const VjVM* vm) {
    return vm && vm->has_exception && vm->last_error == VJ_RESULT_EXCEPTION;
}

inline bool exception_crosses_execution_boundary(const VjVM* vm) {
    return vm && vm->has_exception && vm->stop_at_frame_depth &&
        vm->stack.call_stack.frame_count <= vm->target_frame_depth;
}

void vj_runtime_exception_free_impl(VjRuntimeException* ex);
bool vj_vm_push_exception_handler_impl(VjVM* vm, uint8_t* catch_ip, uint8_t* finally_ip);
VjExceptionFrame* vj_vm_pop_exception_handler_impl(VjVM* vm);
VjResult vj_vm_throw_impl(VjVM* vm, int type, const char* message);
VjResult vj_vm_throwf_v_impl(VjVM* vm, int type, const char* format, va_list args);
VjResult vj_vm_finally_complete_impl(VjVM* vm);
VjValue vj_exception_value_impl(int type, const char* message);
VjValue vj_exception_value_with_payload_impl(int type, const char* message,
                                             VjValue value, bool value_valid);
VjResult vj_vm_throw_value_impl(VjVM* vm, int type, const char* message, VjValue value);
bool vj_vm_has_exception_impl(VjVM* vm);
VjRuntimeException* vj_vm_get_exception_impl(VjVM* vm);
void vj_vm_clear_exception_impl(VjVM* vm);

}  // namespace vj::vm
