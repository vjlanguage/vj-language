/** @file concurrency_interop.cpp */
#include "vj/runtime/concurrency_impl.hpp"
#include "vj/concurrency.hpp"

VjConcurrencyConfig vj_concurrency_default_config(void) {
    return vj::runtime::concurrency_default_config_impl();
}

VjScheduler* vj_scheduler_create(VjVM* vm) {
    return vj::runtime::scheduler_create_impl(vm);
}

VjScheduler* vj_scheduler_create_with_config(VjVM* vm, VjConcurrencyConfig* config) {
    return vj::runtime::scheduler_create_with_config_impl(vm, config);
}

void vj_scheduler_destroy(VjScheduler* sched) {
    vj::runtime::scheduler_destroy_impl(sched);
}

bool vj_scheduler_start(VjScheduler* sched) {
    return vj::runtime::scheduler_start_impl(sched);
}

void vj_scheduler_stop(VjScheduler* sched) {
    vj::runtime::scheduler_stop_impl(sched);
}

void vj_scheduler_run(VjScheduler* sched) {
    vj::runtime::scheduler_run_impl(sched);
}

bool vj_scheduler_step(VjScheduler* sched) {
    return vj::runtime::scheduler_step_impl(sched);
}

VjTask* vj_task_create(VjScheduler* sched, VjTaskFunc* func, VjValue arg) {
    return vj::runtime::task_create_impl(sched, func, arg);
}

VjTask* vj_task_create_with_stack(VjScheduler* sched, VjTaskFunc* func, VjValue arg, size_t stack_size) {
    return vj::runtime::task_create_with_stack_impl(sched, func, arg, stack_size);
}

VjTask* vj_task_create_named(VjScheduler* sched, const char* name, VjTaskFunc* func, VjValue arg) {
    return vj::runtime::task_create_named_impl(sched, name, func, arg);
}

bool vj_task_start(VjTask* task) {
    return vj::runtime::task_start_impl(task);
}

void vj_task_yield(void) {
    vj::runtime::task_yield_impl();
}

void vj_task_sleep_ms(uint64_t milliseconds) {
    vj::runtime::task_sleep_ms_impl(milliseconds);
}

void vj_task_sleep_ns(uint64_t nanoseconds) {
    vj::runtime::task_sleep_ns_impl(nanoseconds);
}

VjTask* vj_task_current(void) {
    return vj::runtime::task_current_impl();
}

VjTask* vj_task_get(VjScheduler* sched, uint64_t id) {
    return vj::runtime::task_get_impl(sched, id);
}

VjValue vj_task_join(VjTask* task) {
    return vj::runtime::task_join_impl(task);
}

bool vj_task_cancel(VjTask* task) {
    return vj::runtime::task_cancel_impl(task);
}

void vj_task_set_priority(VjTask* task, VjTaskPriority priority) {
    vj::runtime::task_set_priority_impl(task, priority);
}

VjTaskState vj_task_get_state(VjTask* task) {
    return vj::runtime::task_get_state_impl(task);
}

VjValue vj_task_get_result(VjTask* task) {
    return vj::runtime::task_get_result_impl(task);
}

VjChannel* vj_channel_create(VjScheduler* sched) {
    return vj::runtime::channel_create_impl(sched);
}

VjChannel* vj_channel_create_buffered(VjScheduler* sched, size_t capacity) {
    return vj::runtime::channel_create_buffered_impl(sched, capacity);
}

void vj_channel_close(VjChannel* chan) {
    vj::runtime::channel_close_impl(chan);
}

void vj_channel_destroy(VjChannel* chan) {
    vj::runtime::channel_destroy_impl(chan);
}

bool vj_channel_send(VjChannel* chan, VjValue value) {
    return vj::runtime::channel_send_impl(chan, value);
}

bool vj_channel_try_send(VjChannel* chan, VjValue value) {
    return vj::runtime::channel_try_send_impl(chan, value);
}

bool vj_channel_send_timeout(VjChannel* chan, VjValue value, uint64_t timeout_ms) {
    return vj::runtime::channel_send_timeout_impl(chan, value, timeout_ms);
}

VjValue vj_channel_recv(VjChannel* chan) {
    return vj::runtime::channel_recv_impl(chan);
}

bool vj_channel_try_recv(VjChannel* chan, VjValue* out) {
    return vj::runtime::channel_try_recv_impl(chan, out);
}

bool vj_channel_recv_timeout(VjChannel* chan, VjValue* out, uint64_t timeout_ms) {
    return vj::runtime::channel_recv_timeout_impl(chan, out, timeout_ms);
}

bool vj_channel_is_closed(VjChannel* chan) {
    return vj::runtime::channel_is_closed_impl(chan);
}

size_t vj_channel_len(VjChannel* chan) {
    return vj::runtime::channel_len_impl(chan);
}

size_t vj_channel_capacity(VjChannel* chan) {
    return vj::runtime::channel_capacity_impl(chan);
}

int vj_channel_select(VjSelectCase* cases, size_t count, uint64_t timeout_ms) {
    return vj::runtime::channel_select_impl(cases, count, timeout_ms);
}

int vj_channel_select_default(VjSelectCase* cases, size_t count) {
    return vj::runtime::channel_select_default_impl(cases, count);
}

VjMutex* vj_mutex_create(void) {
    return vj::runtime::mutex_create_impl();
}

VjMutex* vj_mutex_create_recursive(void) {
    return vj::runtime::mutex_create_recursive_impl();
}

void vj_mutex_destroy(VjMutex* mutex) {
    vj::runtime::mutex_destroy_impl(mutex);
}

void vj_mutex_lock(VjMutex* mutex) {
    vj::runtime::mutex_lock_impl(mutex);
}

bool vj_mutex_try_lock(VjMutex* mutex) {
    return vj::runtime::mutex_try_lock_impl(mutex);
}

bool vj_mutex_lock_timeout(VjMutex* mutex, uint64_t timeout_ms) {
    return vj::runtime::mutex_lock_timeout_impl(mutex, timeout_ms);
}

void vj_mutex_unlock(VjMutex* mutex) {
    vj::runtime::mutex_unlock_impl(mutex);
}

bool vj_mutex_is_locked(VjMutex* mutex) {
    return vj::runtime::mutex_is_locked_impl(mutex);
}

VjSemaphore* vj_semaphore_create(int32_t initial_count) {
    return vj::runtime::semaphore_create_impl(initial_count);
}

VjSemaphore* vj_semaphore_create_bounded(int32_t initial_count, int32_t max_count) {
    return vj::runtime::semaphore_create_bounded_impl(initial_count, max_count);
}

void vj_semaphore_destroy(VjSemaphore* sem) {
    vj::runtime::semaphore_destroy_impl(sem);
}

void vj_semaphore_wait(VjSemaphore* sem) {
    vj::runtime::semaphore_wait_impl(sem);
}

bool vj_semaphore_try_wait(VjSemaphore* sem) {
    return vj::runtime::semaphore_try_wait_impl(sem);
}

bool vj_semaphore_wait_timeout(VjSemaphore* sem, uint64_t timeout_ms) {
    return vj::runtime::semaphore_wait_timeout_impl(sem, timeout_ms);
}

void vj_semaphore_signal(VjSemaphore* sem) {
    vj::runtime::semaphore_signal_impl(sem);
}

int32_t vj_semaphore_get_count(VjSemaphore* sem) {
    return vj::runtime::semaphore_get_count_impl(sem);
}

VjBarrier* vj_barrier_create(uint32_t count) {
    return vj::runtime::barrier_create_impl(count);
}

void vj_barrier_destroy(VjBarrier* barrier) {
    vj::runtime::barrier_destroy_impl(barrier);
}

void vj_barrier_wait(VjBarrier* barrier) {
    vj::runtime::barrier_wait_impl(barrier);
}

void vj_barrier_reset(VjBarrier* barrier, uint32_t count) {
    vj::runtime::barrier_reset_impl(barrier, count);
}

VjCondVar* vj_condvar_create(void) {
    return vj::runtime::condvar_create_impl();
}

void vj_condvar_destroy(VjCondVar* cv) {
    vj::runtime::condvar_destroy_impl(cv);
}

void vj_condvar_wait(VjCondVar* cv, VjMutex* mutex) {
    vj::runtime::condvar_wait_impl(cv, mutex);
}

bool vj_condvar_wait_timeout(VjCondVar* cv, VjMutex* mutex, uint64_t timeout_ms) {
    return vj::runtime::condvar_wait_timeout_impl(cv, mutex, timeout_ms);
}

void vj_condvar_signal(VjCondVar* cv) {
    vj::runtime::condvar_signal_impl(cv);
}

void vj_condvar_broadcast(VjCondVar* cv) {
    vj::runtime::condvar_broadcast_impl(cv);
}

VjWaitGroup* vj_waitgroup_create(void) {
    return vj::runtime::waitgroup_create_impl();
}

void vj_waitgroup_destroy(VjWaitGroup* wg) {
    vj::runtime::waitgroup_destroy_impl(wg);
}

void vj_waitgroup_add(VjWaitGroup* wg, int32_t delta) {
    vj::runtime::waitgroup_add_impl(wg, delta);
}

void vj_waitgroup_done(VjWaitGroup* wg) {
    vj::runtime::waitgroup_done_impl(wg);
}

void vj_waitgroup_wait(VjWaitGroup* wg) {
    vj::runtime::waitgroup_wait_impl(wg);
}

void vj_scheduler_gc_pause(VjScheduler* sched) {
    vj::runtime::scheduler_gc_pause_impl(sched);
}

void vj_scheduler_gc_resume(VjScheduler* sched) {
    vj::runtime::scheduler_gc_resume_impl(sched);
}

void vj_task_gc_safepoint(VjTask* task) {
    vj::runtime::task_gc_safepoint_impl(task);
}

void vj_task_add_gc_root(VjTask* task, void* root) {
    vj::runtime::task_add_gc_root_impl(task, root);
}

void vj_task_remove_gc_root(VjTask* task, void* root) {
    vj::runtime::task_remove_gc_root_impl(task, root);
}

void vj_scheduler_mark_roots(VjScheduler* sched) {
    vj::runtime::scheduler_mark_roots_impl(sched);
}

VjConcurrencyStats* vj_scheduler_get_stats(VjScheduler* sched) {
    return vj::runtime::scheduler_get_stats_impl(sched);
}

void vj_scheduler_reset_stats(VjScheduler* sched) {
    vj::runtime::scheduler_reset_stats_impl(sched);
}

void vj_scheduler_print_stats(VjScheduler* sched, FILE* output) {
    vj::runtime::scheduler_print_stats_impl(sched, output);
}

int vj_scheduler_detect_deadlocks(VjScheduler* sched) {
    return vj::runtime::scheduler_detect_deadlocks_impl(sched);
}

void vj_scheduler_dump(VjScheduler* sched, FILE* output) {
    vj::runtime::scheduler_dump_impl(sched, output);
}

void vj_task_dump(VjTask* task, FILE* output) {
    vj::runtime::task_dump_impl(task, output);
}

const char* vj_task_state_name(VjTaskState state) {
    return vj::runtime::task_state_name_impl(state);
}

const char* vj_block_reason_name(VjBlockReason reason) {
    return vj::runtime::block_reason_name_impl(reason);
}
