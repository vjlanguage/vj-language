/**
 * @file vm_event_loop_host.cpp
 * @brief Application-runtime-owned VM event-loop host boundary.
 */

#include "vj/vm_event_loop_host.hpp"

#include "vj/runtime/event_loop_impl.hpp"
#include "vj/runtime/js_promise_impl.hpp"
#include "vm/vm_context_internal.hpp"

VjResult vj_vm_drain_event_loop_until_idle(VjVM* vm) {
    if (!vm) return VJ_RESULT_INVALID_ARGUMENT;

    vj::vm::VmExecutionScope execution_scope(vm);
    if (!execution_scope) return VJ_RESULT_WRONG_THREAD;
    (void)vj::runtime::event_loop_drain_until_idle_impl();
    const bool unhandled_rejection =
        vj::runtime::js_promise_flush_unhandled_rejections_impl();
    return unhandled_rejection ? VJ_RESULT_RUNTIME_ERROR : VJ_RESULT_OK;
}
