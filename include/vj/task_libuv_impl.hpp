#pragma once

#include "stdlib/task_libuv.hpp"

namespace vj::stdlib {

bool vj_task_uv_available_impl(void);
bool vj_task_uv_start_work_impl(VjPromise* promise, VjTaskUvWorkFn work,
                                VjTaskUvWorkAfterFn after,
                                VjTaskUvWorkDestroyFn destroy, void* user_data);
bool vj_task_uv_start_db_work_impl(VjPromise* promise, VjTaskUvWorkFn work,
                                   VjTaskUvWorkAfterFn after,
                                   VjTaskUvWorkDestroyFn destroy, void* user_data);
bool vj_task_uv_start_work_with_deadline_impl(
    VjPromise* promise, VjTaskUvWorkFn work, VjTaskUvWorkAfterFn after,
    VjTaskUvWorkDestroyFn destroy, void* user_data, int64_t timeout_ms);
bool vj_task_uv_start_timer_impl(int64_t delay_ms, VjPromise* promise, uint64_t value_bits);
bool vj_task_uv_start_pool_result_impl(VjPromise* promise, uint64_t value_bits);
bool vj_task_uv_start_tcp_loopback_impl(VjPromise* promise, uint64_t value_bits);
bool vj_task_uv_start_udp_loopback_impl(VjPromise* promise, uint64_t value_bits);
bool vj_task_uv_cancel_for_future_impl(VjFuture* future);
void vj_task_uv_detach_future_impl(VjFuture* future);
bool vj_task_uv_begin_shutdown_vm_impl(VjVM* vm);
void vj_task_uv_cleanup_vm_impl(VjVM* vm);
void vj_task_uv_cleanup_impl(void);
size_t vj_task_uv_pump_impl(void);
bool vj_task_uv_loop_alive_impl(void);
bool vj_task_uv_has_pending_work_impl(void);
bool vj_task_uv_has_pending_language_work_impl(void);
bool vj_task_uv_schedule_timeout_impl(int64_t delay_ms, VjTaskUvCallbackFn fn,
                                      void* user_data);
bool vj_task_uv_schedule_timeout_handle_impl(
    int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data,
    VjTaskUvTimeoutHandle* output);
bool vj_task_uv_cancel_timeout_handle_impl(VjTaskUvTimeoutHandle handle);
bool vj_task_uv_schedule_immediate_impl(VjTaskUvCallbackFn fn, void* user_data);
bool vj_task_uv_run_once_impl(void);
bool vj_task_uv_run_once_for_impl(int64_t timeout_ms);
bool vj_task_uv_wakeup_impl(void);
bool vj_task_uv_wakeup_for_vm_impl(VjVM* vm);
bool vj_task_uv_register_realm_resource_impl(
    void* resource, VjTaskUvRealmResourceShutdownFn shutdown_fn);
bool vj_task_uv_unregister_realm_resource_impl(void* resource);
bool vj_task_uv_has_open_owner_realm_impl(void);
bool vj_task_uv_with_open_owner_realm_impl(VjTaskUvRealmVisitFn visit,
                                            void* user_data);
bool vj_task_uv_with_closing_owner_realm_impl(VjTaskUvRealmVisitFn visit,
                                               void* user_data);
bool vj_task_uv_with_owner_callback_realm_impl(VjTaskUvRealmVisitFn visit,
                                                void* user_data);
bool vj_task_uv_complete_realm_handle_close_impl(uv_handle_s* handle);
bool vj_task_uv_complete_realm_request_impl(uv_req_s* request);
void vj_task_uv_set_wakeup_lease_hook_impl(VjTaskUvWakeupLeaseHook hook,
                                           void* user_data);
size_t vj_task_uv_realm_count_impl(void);
bool vj_task_uv_ledger_stats_impl(VjTaskUvLedgerStats* out_stats);
void vj_task_uv_fail_next_impl(VjTaskUvFailurePoint point);

} // namespace vj::stdlib
