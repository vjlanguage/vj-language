/** @file js_promise_interop.cpp */
#include "vj/runtime/js_promise_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/js_promise.hpp"
#include "vj/value.hpp"

#include <cstdint>
#include <cstdio>
#include <mutex>

#if defined(__APPLE__)
#include <dlfcn.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
#define VJ_PROMISE_CALLER_ADDRESS() __builtin_return_address(0)
#else
#define VJ_PROMISE_CALLER_ADDRESS() nullptr
#endif

namespace {

std::mutex& promise_reference_trace_lock() {
    static std::mutex lock;
    return lock;
}

void trace_promise_reference_event(const char* event,
                                   VjJsPromiseHandle handle,
                                   const void* caller,
                                   const void* object = nullptr) {
    const auto& path = vj::runtime::runtime_diagnostic_config()
                           .js_promise_reference_trace_file;
    if (path.empty()) return;

    std::lock_guard<std::mutex> const guard(promise_reference_trace_lock());
    FILE* const output = std::fopen(path.c_str(), "a");
    if (!output) return;

    const char* image_path = "";
    const char* symbol = "";
    std::uintptr_t image_base = 0;
#if defined(__APPLE__)
    Dl_info info{};
    if (caller && dladdr(caller, &info) != 0) {
        image_path = info.dli_fname ? info.dli_fname : "";
        symbol = info.dli_sname ? info.dli_sname : "";
        image_base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
    }
#endif
    std::fprintf(output,
                 "{\"event\":\"%s\",\"handle\":%lld,"
                 "\"object\":\"%p\",\"caller\":\"%p\","
                 "\"image_base\":\"0x%llx\",\"image\":\"%s\","
                 "\"symbol\":\"%s\"}\n",
                 event, static_cast<long long>(handle), object, caller,
                 static_cast<unsigned long long>(image_base), image_path, symbol);
    std::fclose(output);
}

}  // namespace

// Weak no-op for native-link archives (no VM GC). VM builds override with the
// strong definition in value.cpp.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak))
#endif
void vj_gc_register_allocated_object(VjObj* obj, size_t size) {
    (void)obj;
    (void)size;
}

void vj_js_promise_set_call_host(VjJsPromiseCallFn* fn, void* ctx) {
    vj::runtime::js_promise_set_call_host_impl(fn, ctx);
}

VjJsPromiseHandle vj_js_promise_create(void) {
    VjJsPromiseHandle const handle = vj::runtime::js_promise_create_impl();
    trace_promise_reference_event("create_callsite", handle, VJ_PROMISE_CALLER_ADDRESS());
    return handle;
}

VjJsPromiseObject* vj_js_promise_wrap_handle(int64_t handle) {
    VjJsPromiseObject* const object = vj::runtime::js_promise_wrap_handle_impl(handle);
    trace_promise_reference_event("wrap", handle, VJ_PROMISE_CALLER_ADDRESS(), object);
    return object;
}

uint64_t vj_js_promise_box_handle(VjJsPromiseHandle handle) {
    uint64_t const bits = vj::runtime::js_promise_box_handle_impl(handle);
    void* const object = vj_is_obj(VjValue{.bits = bits})
        ? static_cast<void*>(vj_as_obj(VjValue{.bits = bits})) : nullptr;
    trace_promise_reference_event("box", handle, VJ_PROMISE_CALLER_ADDRESS(), object);
    return bits;
}

VjJsPromiseHandle vj_js_promise_unbox_value_bits(uint64_t value_bits) {
    return vj::runtime::js_promise_unbox_value_bits_impl(value_bits);
}

bool vj_js_promise_resolve(VjJsPromiseHandle handle, uint64_t value_bits) {
    return vj::runtime::js_promise_resolve_impl(handle, value_bits);
}

bool vj_js_promise_reject(VjJsPromiseHandle handle, uint64_t reason_bits) {
    return vj::runtime::js_promise_reject_impl(handle, reason_bits);
}

VjJsPromiseHandle vj_js_promise_then(VjJsPromiseHandle parent, uint64_t on_fulfilled_bits,
                                     uint64_t on_rejected_bits) {
    return vj::runtime::js_promise_then_impl(parent, on_fulfilled_bits, on_rejected_bits);
}

VjJsPromiseHandle vj_js_promise_finally(VjJsPromiseHandle parent, uint64_t on_finally_bits) {
    return vj::runtime::js_promise_finally_impl(parent, on_finally_bits);
}

VjJsPromiseState vj_js_promise_state(VjJsPromiseHandle handle) {
    return vj::runtime::js_promise_state_impl(handle);
}

uint64_t vj_js_promise_result_bits(VjJsPromiseHandle handle) {
    return vj::runtime::js_promise_result_bits_impl(handle);
}

bool vj_js_promise_is_handle(VjJsPromiseHandle handle) {
    return vj::runtime::js_promise_is_handle_impl(handle);
}

bool vj_js_promise_subscribe_settle(VjJsPromiseHandle handle, VjJsPromiseSettleFn* fn,
                                    void* user_data) {
    return vj::runtime::js_promise_subscribe_settle_impl(handle, fn, user_data);
}

void vj_js_promise_mark_handled(VjJsPromiseHandle handle) {
    vj::runtime::js_promise_mark_handled_impl(handle);
}

void vj_js_promise_set_unhandled_rejection_handler(uint64_t callable_bits) {
    vj::runtime::js_promise_set_unhandled_rejection_handler_impl(callable_bits);
}

bool vj_js_promise_flush_unhandled_rejections(void) {
    return vj::runtime::js_promise_flush_unhandled_rejections_impl();
}

void vj_js_promise_retain(VjJsPromiseHandle handle) {
    trace_promise_reference_event("retain", handle, VJ_PROMISE_CALLER_ADDRESS());
    vj::runtime::js_promise_retain_impl(handle, "public-api");
}

void vj_js_promise_release(VjJsPromiseHandle handle) {
    trace_promise_reference_event("release", handle, VJ_PROMISE_CALLER_ADDRESS());
    vj::runtime::js_promise_release_impl(handle, "public-api");
}

void vj_js_promise_for_each_root(void (*fn)(uint64_t bits, void* ctx), void* ctx) {
    vj::runtime::js_promise_for_each_root_impl(fn, ctx);
}

void vj_js_promise_reset_for_tests(void) {
    vj::runtime::js_promise_reset_for_tests_impl();
}

#undef VJ_PROMISE_CALLER_ADDRESS
