#include "vj/task_libuv_impl.hpp"

#define VJ_TASK_UV_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_TASK_UV_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_TASK_UV_FACADE(bool, vj_task_uv_available, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_work,
                  (VjPromise* promise, VjTaskUvWorkFn work,
                   VjTaskUvWorkAfterFn after, VjTaskUvWorkDestroyFn destroy,
                   void* user_data),
                  (promise, work, after, destroy, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_db_work,
                  (VjPromise* promise, VjTaskUvWorkFn work,
                   VjTaskUvWorkAfterFn after, VjTaskUvWorkDestroyFn destroy,
                   void* user_data),
                  (promise, work, after, destroy, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_work_with_deadline,
                  (VjPromise* promise, VjTaskUvWorkFn work,
                   VjTaskUvWorkAfterFn after, VjTaskUvWorkDestroyFn destroy,
                   void* user_data, int64_t timeout_ms),
                  (promise, work, after, destroy, user_data, timeout_ms))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_timer,
                  (int64_t delay_ms, VjPromise* promise, uint64_t value_bits),
                  (delay_ms, promise, value_bits))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_pool_result,
                  (VjPromise* promise, uint64_t value_bits), (promise, value_bits))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_tcp_loopback,
                  (VjPromise* promise, uint64_t value_bits), (promise, value_bits))
VJ_TASK_UV_FACADE(bool, vj_task_uv_start_udp_loopback,
                  (VjPromise* promise, uint64_t value_bits), (promise, value_bits))
VJ_TASK_UV_FACADE(bool, vj_task_uv_cancel_for_future, (VjFuture* future), (future))
VJ_TASK_UV_VOID_FACADE(vj_task_uv_detach_future, (VjFuture* future), (future))
VJ_TASK_UV_FACADE(bool, vj_task_uv_begin_shutdown_vm, (VjVM* vm), (vm))
VJ_TASK_UV_VOID_FACADE(vj_task_uv_cleanup_vm, (VjVM* vm), (vm))
VJ_TASK_UV_VOID_FACADE(vj_task_uv_cleanup, (void), ())
VJ_TASK_UV_FACADE(size_t, vj_task_uv_pump, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_loop_alive, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_has_pending_work, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_has_pending_language_work, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_schedule_timeout,
                  (int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data),
                  (delay_ms, fn, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_schedule_timeout_handle,
                  (int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data,
                   VjTaskUvTimeoutHandle* output),
                  (delay_ms, fn, user_data, output))
VJ_TASK_UV_FACADE(bool, vj_task_uv_cancel_timeout_handle,
                  (VjTaskUvTimeoutHandle handle), (handle))
VJ_TASK_UV_FACADE(bool, vj_task_uv_schedule_immediate,
                  (VjTaskUvCallbackFn fn, void* user_data), (fn, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_run_once, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_run_once_for,
                  (int64_t timeout_ms), (timeout_ms))
VJ_TASK_UV_FACADE(bool, vj_task_uv_wakeup, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_wakeup_for_vm, (VjVM* vm), (vm))
VJ_TASK_UV_FACADE(bool, vj_task_uv_register_realm_resource,
                  (void* resource, VjTaskUvRealmResourceShutdownFn shutdown_fn),
                  (resource, shutdown_fn))
VJ_TASK_UV_FACADE(bool, vj_task_uv_unregister_realm_resource,
                  (void* resource), (resource))
VJ_TASK_UV_FACADE(bool, vj_task_uv_has_open_owner_realm, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_with_open_owner_realm,
                  (VjTaskUvRealmVisitFn visit, void* user_data),
                  (visit, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_with_closing_owner_realm,
                  (VjTaskUvRealmVisitFn visit, void* user_data),
                  (visit, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_with_owner_callback_realm,
                  (VjTaskUvRealmVisitFn visit, void* user_data),
                  (visit, user_data))
VJ_TASK_UV_FACADE(bool, vj_task_uv_complete_realm_handle_close,
                  (uv_handle_s* handle), (handle))
VJ_TASK_UV_FACADE(bool, vj_task_uv_complete_realm_request,
                  (uv_req_s* request), (request))
VJ_TASK_UV_VOID_FACADE(vj_task_uv_set_wakeup_lease_hook,
                       (VjTaskUvWakeupLeaseHook hook, void* user_data),
                       (hook, user_data))
VJ_TASK_UV_FACADE(size_t, vj_task_uv_realm_count, (void), ())
VJ_TASK_UV_FACADE(bool, vj_task_uv_ledger_stats,
                  (VjTaskUvLedgerStats* out_stats), (out_stats))
VJ_TASK_UV_VOID_FACADE(vj_task_uv_fail_next,
                       (VjTaskUvFailurePoint point), (point))

#undef VJ_TASK_UV_FACADE
#undef VJ_TASK_UV_VOID_FACADE
