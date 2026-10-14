#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/async.hpp"
namespace vj::runtime {
void async_set_ownership_impl(VjAsyncOwnership ownership);
void async_clear_ownership_impl(void);
VjAsyncOwnership async_ownership_snapshot_impl(void);
VjFuture* future_create_impl(void);
void future_retain_impl(VjFuture* future);
void future_release_impl(VjFuture* future);
VjFutureState future_state_impl(const VjFuture* future);
bool future_is_complete_impl(const VjFuture* future);
bool future_get_impl(VjFuture* future, uint64_t* out_value, void** out_error);
VjFutureWaitResult future_wait_for_impl(VjFuture* future, uint64_t timeout_ms, uint64_t* out_value, void** out_error);
bool future_poll_impl(VjFuture* future);
void future_on_complete_impl(VjFuture* future, VjAsyncCallback callback, void* user_data);
VjFutureSubscription future_subscribe_impl(VjFuture* future, VjAsyncCallback callback, void* user_data);
bool future_unsubscribe_impl(VjFuture* future, VjFutureSubscription subscription);
bool future_cancel_impl(VjFuture* future);
bool future_try_start_impl(VjFuture* future);
// Internal task results may expose a Future without needing a separate
// Promise write-side object. Public Promise APIs continue to use their own
// completion guard and call these same Future transitions.
bool future_resolve_impl(VjFuture* future, uint64_t value);
bool future_reject_impl(VjFuture* future, void* error);
VjPromise* promise_create_impl(void);
VjFuture* promise_get_future_impl(VjPromise* promise);
bool promise_resolve_impl(VjPromise* promise, uint64_t value);
bool promise_reject_impl(VjPromise* promise, void* error);
void promise_destroy_impl(VjPromise* promise);
VjAsyncTask* async_task_create_impl(VjAsyncTaskFn func, void* arg);
VjAsyncTask* async_task_create_owned_impl(VjAsyncTaskFn func, void* arg, VjAsyncTaskArgOwnership ownership);
VjAsyncTaskState async_task_state_impl(const VjAsyncTask* task);
VjFuture* async_task_future_impl(VjAsyncTask* task);
void async_task_destroy_impl(VjAsyncTask* task);
bool async_await_impl(VjAsyncContext* ctx, VjFuture* future, uint64_t* out_value);
void async_yield_impl(VjAsyncContext* ctx);
void async_return_impl(VjAsyncContext* ctx, uint64_t value);
void async_throw_impl(VjAsyncContext* ctx, void* error);
VjExecutorConfig executor_default_config_impl(void);
VjAsyncExecutor* executor_create_impl(VjExecutorConfig config);
void executor_destroy_impl(VjAsyncExecutor* executor);
VjFuture* executor_spawn_impl(VjAsyncExecutor* executor, VjAsyncTaskFn func, void* arg);
VjFuture* executor_spawn_owned_impl(VjAsyncExecutor* executor, VjAsyncTaskFn func, void* arg, VjAsyncTaskArgOwnership ownership);
bool executor_submit_impl(VjAsyncExecutor* executor, void (*func)(void*), void* arg);
void executor_run_impl(VjAsyncExecutor* executor);
bool executor_tick_impl(VjAsyncExecutor* executor);
void executor_shutdown_impl(VjAsyncExecutor* executor);
bool executor_is_running_impl(const VjAsyncExecutor* executor);
size_t executor_pending_count_impl(const VjAsyncExecutor* executor);
VjAsyncExecutor* executor_global_impl(void);
void executor_global_init_impl(VjExecutorConfig config);
void executor_global_shutdown_impl(void);
VjFuture* future_resolved_impl(uint64_t value);
VjFuture* future_rejected_impl(void* error);
VjFuture* future_all_impl(VjFuture** futures, size_t count);
VjFuture* future_race_impl(VjFuture** futures, size_t count);
VjFuture* future_delay_impl(uint64_t milliseconds, VjAsyncExecutor* executor);
VjFuture* future_then_impl(VjFuture* future, VjFutureMapper mapper, void* user_data);
VjFuture* future_catch_impl(VjFuture* future, VjFutureErrorHandler handler, void* user_data);
VjFuture* async_read_ready_impl(VjAsyncExecutor* executor, int fd);
VjFuture* async_write_ready_impl(VjAsyncExecutor* executor, int fd);
}  // namespace vj::runtime
