#pragma once

#include "vj/vm.hpp"
#include "vj/async.hpp"

#include <cstdint>

namespace vj::vm {

/** Diagnostic-only counters for compiler-created owner-thread async bodies. */
struct VjVMAsyncActivationDiagnostics {
    std::uint64_t submissions = 0;
    std::uint64_t task_calls_allocated = 0;
    std::uint64_t ready_queue_insertions = 0;
    std::uint64_t ready_queue_pops = 0;
    std::uint64_t direct_queue_removals = 0;
    std::uint64_t queue_scan_items = 0;
    std::uint64_t continuation_owner_frame_scan_items = 0;
    std::uint64_t parked_value_slots_copied = 0;
    std::uint64_t restored_value_slots_copied = 0;
    std::uint64_t parked_value_copy_time_ns = 0;
    std::uint64_t restored_value_copy_time_ns = 0;
    std::uint64_t parked_frame_records_copied = 0;
    std::uint64_t restored_frame_records_copied = 0;
    std::uint64_t parked_frame_capture_time_ns = 0;
    std::uint64_t restored_frame_capture_time_ns = 0;
    std::uint64_t parked_value_buffer_growths = 0;
    std::uint64_t parked_value_buffer_bytes_allocated = 0;
    std::uint64_t parked_frame_buffer_growths = 0;
    std::uint64_t parked_frame_buffer_bytes_allocated = 0;
    std::uint64_t roots_installed = 0;
    std::uint64_t native_handles_captured = 0;
    std::uint64_t response_sinks_acquired = 0;
    std::uint64_t completions = 0;
    std::uint64_t completions_without_suspend = 0;
    std::uint64_t suspend_events = 0;
    std::uint64_t resume_events = 0;
    std::uint64_t failed_resume_events = 0;
    std::uint64_t future_result_promise_roots = 0;
    std::uint64_t future_result_returned_root_matches = 0;
    std::uint64_t future_result_values_with_returned_root = 0;
    std::uint64_t duplicate_returned_roots_for_future_results = 0;
    std::uint64_t duplicate_future_result_promise_roots = 0;
    std::uint64_t future_value_release_callbacks = 0;
    std::uint64_t future_value_release_root_matches = 0;
    std::uint64_t future_owner_release_calls = 0;
    std::uint64_t task_future_refcount_one_at_settle = 0;
    std::uint64_t task_future_refcount_two_at_settle = 0;
    std::uint64_t task_future_refcount_other_at_settle = 0;
    std::uint64_t task_future_refcount_three_at_settle = 0;
    std::uint64_t task_future_refcount_four_at_settle = 0;
    std::uint64_t task_future_refcount_five_at_settle = 0;
    std::uint64_t task_future_refcount_six_at_settle = 0;
    std::uint64_t task_future_refcount_seven_plus_at_settle = 0;
    std::uint64_t live_call_promise_values = 0;
    std::uint64_t parked_promise_values = 0;
    std::uint64_t deferred_promise_releases = 0;
};

/** Read activation diagnostics collected only when VJ_VM_STATS_FILE is set. */
void vj_vm_task_async_diagnostics_impl(
    VjVM* vm, VjVMAsyncActivationDiagnostics* out);

/** Create a promise whose future owns managed results through the VM task runtime. */
VjPromise* vj_vm_task_create_promise_impl(VjVM* vm);
/** Root a managed value before resolving a VM-owned native task future. */
void vj_vm_task_track_future_result_impl(VjVM* vm, uint64_t value_bits);
VjFuture* vj_vm_task_submit_opts_impl(VjVM* vm, VjValue callee, const VjValue* args,
                                      int arg_count, const VjVMTaskSubmitOptions* options);
VjFuture* vj_vm_task_submit_impl(VjVM* vm, VjValue callee, const VjValue* args, int arg_count);
bool vj_task_set_close_on_cancel_files_impl(VjTaskObject* task, bool close_on_cancel,
                                            const VjValue* files, size_t file_count);
void vj_task_apply_close_on_cancel_impl(VjTaskObject* task);
size_t vj_vm_task_pump_impl(VjVM* vm, size_t max_tasks);
/** Start one owner-activation task without a ready-queue round trip. */
bool vj_vm_task_start_owner_activation_impl(VjVM* vm, VjFuture* future);
bool vj_vm_task_has_pending_impl(const VjVM* vm);
bool vj_vm_can_await_suspend_impl(const VjVM* vm);
bool vj_vm_request_await_suspend_impl(VjVM* vm, VjFuture* future);
bool vj_vm_task_is_owner_thread_impl(const VjVM* vm);
void vj_vm_task_fail_next_impl(VjVM* vm, VjVMTaskFailurePoint point);
bool vj_vm_task_consume_failure_impl(VjVM* vm, VjVMTaskFailurePoint point);
VjResult vj_vm_task_error_result_impl(const void* error);
const char* vj_vm_task_error_message_impl(const void* error);
bool vj_vm_task_error_has_value_impl(const void* error);
bool vj_vm_task_error_value_impl(const void* error, VjValue* out_value);
void* vj_vm_make_await_reject_error_impl(VjVM* vm, VjValue reason);

}  // namespace vj::vm
