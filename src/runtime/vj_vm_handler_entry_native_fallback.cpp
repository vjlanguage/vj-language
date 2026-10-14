/** @file vj_vm_handler_entry_native_fallback.cpp */

#include "vj/vm_call_value_impl.hpp"
#include "vj/vm_stdlib_net_impl.hpp"

namespace vj::vm {

// Standalone native executables do not contain a VjVM.  Keep the shared native
// networking archive link-complete with a weak provider; the VM executable's
// strong provider in vm_stdlib_dispatch.cpp takes precedence when present.
#if defined(__GNUC__) || defined(__clang__)
#define VJ_NATIVE_HANDLER_ENTRY_FALLBACK __attribute__((weak))
#else
#define VJ_NATIVE_HANDLER_ENTRY_FALLBACK
#endif

bool VJ_NATIVE_HANDLER_ENTRY_FALLBACK vj_vm_prepare_handler_entry_impl(
    VjVM* /*vm*/, VjValue /*callable*/, VjVmHandlerEntry* /*entry*/) {
    return false;
}

bool VJ_NATIVE_HANDLER_ENTRY_FALLBACK vj_vm_prepare_handler_entry_if_ready_impl(
    VjVM* /*vm*/, VjValue /*callable*/, VjVmHandlerEntry* /*entry*/) {
    return false;
}

VjTierInvokeResult VJ_NATIVE_HANDLER_ENTRY_FALLBACK
vj_vm_invoke_handler_entry_discard_impl(VjVmHandlerEntry* /*entry*/, VjValue /*first*/,
                                        VjValue /*second*/) {
    return VjTierInvokeResult::NotHandled;
}

VjTierInvokeResult VJ_NATIVE_HANDLER_ENTRY_FALLBACK
vj_vm_invoke_http_frame_entry_discard_impl(
    VjVmHandlerEntry* /*entry*/, vj::runtime::VjHttpRequestFrame* /*request*/,
    vj::runtime::VjHttpResponseSink* /*response*/) {
    return VjTierInvokeResult::NotHandled;
}

VjTierInvokeResult VJ_NATIVE_HANDLER_ENTRY_FALLBACK
vj_vm_invoke_async_handler_owner_impl(VjVM* /*vm*/, VjValue /*callable*/,
                                      VjValue /*first*/, VjValue /*second*/,
                                      VjValue* /*result*/,
                                      vj::runtime::VjHttpResponseSink* /*response_sink*/) {
    return VjTierInvokeResult::NotHandled;
}

std::size_t VJ_NATIVE_HANDLER_ENTRY_FALLBACK
vj_vm_pump_owner_tasks_impl(VjVM* /*vm*/, std::size_t /*max_tasks*/) {
    return 0;
}

#undef VJ_NATIVE_HANDLER_ENTRY_FALLBACK

} // namespace vj::vm
