/** @file async_interop.cpp */
#include "vj/runtime/async_impl.hpp"
#include "vj/async.hpp"
void vj_async_set_ownership(VjAsyncOwnership ownership) {
    vj::runtime::async_set_ownership_impl(ownership);
}

void vj_async_clear_ownership(void) {
    vj::runtime::async_clear_ownership_impl();
}

VjFuture* vj_future_create(void) {
    return vj::runtime::future_create_impl();
}

void vj_future_retain(VjFuture* future) {
    vj::runtime::future_retain_impl(future);
}

void vj_future_release(VjFuture* future) {
    vj::runtime::future_release_impl(future);
}

VjFutureState vj_future_state(const VjFuture* future) {
    return vj::runtime::future_state_impl(future);
}

bool vj_future_is_complete(const VjFuture* future) {
    return vj::runtime::future_is_complete_impl(future);
}

bool vj_future_get(VjFuture* future, uint64_t* out_value, void** out_error) {
    return vj::runtime::future_get_impl(future, out_value, out_error);
}

VjFutureWaitResult vj_future_wait_for(VjFuture* future, uint64_t timeout_ms, uint64_t* out_value, void** out_error) {
    return vj::runtime::future_wait_for_impl(future, timeout_ms, out_value, out_error);
}

bool vj_future_poll(VjFuture* future) {
    return vj::runtime::future_poll_impl(future);
}

void vj_future_on_complete(VjFuture* future, VjAsyncCallback* callback, void* user_data) {
    vj::runtime::future_on_complete_impl(future, callback, user_data);
}

VjFutureSubscription vj_future_subscribe(VjFuture* future, VjAsyncCallback* callback, void* user_data) {
    return vj::runtime::future_subscribe_impl(future, callback, user_data);
}

bool vj_future_unsubscribe(VjFuture* future, VjFutureSubscription subscription) {
    return vj::runtime::future_unsubscribe_impl(future, subscription);
}

bool vj_future_cancel(VjFuture* future) {
    return vj::runtime::future_cancel_impl(future);
}

bool vj_future_try_start(VjFuture* future) {
    return vj::runtime::future_try_start_impl(future);
}

VjPromise* vj_promise_create(void) {
    return vj::runtime::promise_create_impl();
}

VjFuture* vj_promise_get_future(VjPromise* promise) {
    return vj::runtime::promise_get_future_impl(promise);
}

bool vj_promise_resolve(VjPromise* promise, uint64_t value) {
    return vj::runtime::promise_resolve_impl(promise, value);
}

bool vj_promise_reject(VjPromise* promise, void* error) {
    return vj::runtime::promise_reject_impl(promise, error);
}

void vj_promise_destroy(VjPromise* promise) {
    vj::runtime::promise_destroy_impl(promise);
}

VjAsyncTask* vj_async_task_create(VjAsyncTaskFn* func, void* arg) {
    return vj::runtime::async_task_create_impl(func, arg);
}

VjAsyncTask* vj_async_task_create_owned(VjAsyncTaskFn* func, void* arg, VjAsyncTaskArgOwnership ownership) {
    return vj::runtime::async_task_create_owned_impl(func, arg, ownership);
}

VjAsyncTaskState vj_async_task_state(const VjAsyncTask* task) {
    return vj::runtime::async_task_state_impl(task);
}

VjFuture* vj_async_task_future(VjAsyncTask* task) {
    return vj::runtime::async_task_future_impl(task);
}

void vj_async_task_destroy(VjAsyncTask* task) {
    vj::runtime::async_task_destroy_impl(task);
}

bool vj_async_await(VjAsyncContext* ctx, VjFuture* future, uint64_t* out_value) {
    return vj::runtime::async_await_impl(ctx, future, out_value);
}

void vj_async_yield(VjAsyncContext* ctx) {
    vj::runtime::async_yield_impl(ctx);
}

void vj_async_return(VjAsyncContext* ctx, uint64_t value) {
    vj::runtime::async_return_impl(ctx, value);
}

void vj_async_throw(VjAsyncContext* ctx, void* error) {
    vj::runtime::async_throw_impl(ctx, error);
}

VjExecutorConfig vj_executor_default_config(void) {
    return vj::runtime::executor_default_config_impl();
}

VjAsyncExecutor* vj_executor_create(VjExecutorConfig config) {
    return vj::runtime::executor_create_impl(config);
}

void vj_executor_destroy(VjAsyncExecutor* executor) {
    vj::runtime::executor_destroy_impl(executor);
}

VjFuture* vj_executor_spawn(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg) {
    return vj::runtime::executor_spawn_impl(executor, func, arg);
}

VjFuture* vj_executor_spawn_owned(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg, VjAsyncTaskArgOwnership ownership) {
    return vj::runtime::executor_spawn_owned_impl(executor, func, arg, ownership);
}

bool vj_executor_submit(VjAsyncExecutor* executor, void (*func)(void*), void* arg) {
    return vj::runtime::executor_submit_impl(executor, func, arg);
}

void vj_executor_run(VjAsyncExecutor* executor) {
    vj::runtime::executor_run_impl(executor);
}

bool vj_executor_tick(VjAsyncExecutor* executor) {
    return vj::runtime::executor_tick_impl(executor);
}

void vj_executor_shutdown(VjAsyncExecutor* executor) {
    vj::runtime::executor_shutdown_impl(executor);
}

bool vj_executor_is_running(const VjAsyncExecutor* executor) {
    return vj::runtime::executor_is_running_impl(executor);
}

size_t vj_executor_pending_count(const VjAsyncExecutor* executor) {
    return vj::runtime::executor_pending_count_impl(executor);
}

VjAsyncExecutor* vj_executor_global(void) {
    return vj::runtime::executor_global_impl();
}

void vj_executor_global_init(VjExecutorConfig config) {
    vj::runtime::executor_global_init_impl(config);
}

void vj_executor_global_shutdown(void) {
    vj::runtime::executor_global_shutdown_impl();
}

VjFuture* vj_future_resolved(uint64_t value) {
    return vj::runtime::future_resolved_impl(value);
}

VjFuture* vj_future_rejected(void* error) {
    return vj::runtime::future_rejected_impl(error);
}

VjFuture* vj_future_all(VjFuture** futures, size_t count) {
    return vj::runtime::future_all_impl(futures, count);
}

VjFuture* vj_future_race(VjFuture** futures, size_t count) {
    return vj::runtime::future_race_impl(futures, count);
}

VjFuture* vj_future_delay(uint64_t milliseconds, VjAsyncExecutor* executor) {
    return vj::runtime::future_delay_impl(milliseconds, executor);
}

VjFuture* vj_future_then(VjFuture* future, VjFutureMapper* mapper, void* user_data) {
    return vj::runtime::future_then_impl(future, mapper, user_data);
}

VjFuture* vj_future_catch(VjFuture* future, VjFutureErrorHandler* handler, void* user_data) {
    return vj::runtime::future_catch_impl(future, handler, user_data);
}

VjFuture* vj_async_read_ready(VjAsyncExecutor* executor, int fd) {
    return vj::runtime::async_read_ready_impl(executor, fd);
}

VjFuture* vj_async_write_ready(VjAsyncExecutor* executor, int fd) {
    return vj::runtime::async_write_ready_impl(executor, fd);
}
