#pragma once

#include <cstddef>
#include <cstdint>

#include "vj/runtime/vj_http_execution_frame.hpp"
#include "vj/vm_call_value_impl.hpp"


namespace vj::vm {

// Install the VM-owned native network backend before prepared-state restore.
// Listener calls still use the same idempotent installation path.
void vj_vm_install_native_net_host_backend_impl(VjVM* vm);

void vj_net_stage_poll_body_impl(int server_id, uint64_t conn_id, const char* body,
                                  size_t body_len);

VjTierInvokeResult vj_vm_invoke_http_frame_entry_discard_impl(
    VjVmHandlerEntry* entry,
    vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response);

// Invoke a synchronous source middleware through the borrowed HTTP frame
// contract. The third source argument is a VM-owned zero-argument next
// capability; no public Request/Response aggregate is materialized.
#if defined(VJ_NATIVE_NET_OPTIONAL_VM_ENTRY) && defined(__APPLE__)
#define VJ_VM_HTTP_ENTRY_OPTIONAL __attribute__((weak_import))
#elif defined(VJ_NATIVE_NET_OPTIONAL_VM_ENTRY)
#define VJ_VM_HTTP_ENTRY_OPTIONAL __attribute__((weak))
#else
#define VJ_VM_HTTP_ENTRY_OPTIONAL
#endif

VjTierInvokeResult vj_vm_invoke_http_frame_middleware_entry_impl(
    VjVmHandlerEntry* entry,
    vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response,
    bool* next_called) VJ_VM_HTTP_ENTRY_OPTIONAL;

// Invoke an async source handler with VM-owned Request and Response values.
// Transport frame bytes and route metadata are borrowed only while creating
// those values. The native transport subscribes the returned Promise.
VjTierInvokeResult vj_vm_invoke_async_http_frame_entry_impl(
    VjVM* vm, VjValue callable,
    vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response,
    const vj::runtime::VjHttpAsyncRouteMetadata* route,
    VjValue* result) VJ_VM_HTTP_ENTRY_OPTIONAL;

// Invoke the VM-owned HTTP dispatcher with a transport request. The VM
// creates the request capability and response scope in its own value realm;
// callers must not materialize a native-runtime Request object and pass its
// raw bits into the VM.
} // namespace vj::vm

#undef VJ_VM_HTTP_ENTRY_OPTIONAL
