/**
 * @file test_concurrency.cpp
 * @brief Comprehensive tests for VJ Concurrency System
 */

#include "doctest/doctest.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/concurrency.hpp"
#include "vj/value.hpp"



// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("default_config") {
    VjConcurrencyConfig const config = vj_concurrency_default_config();

    REQUIRE((config.num_workers) == (1));
    REQUIRE((config.default_stack_size) == (VJ_TASK_STACK_SIZE_DEFAULT));
    REQUIRE((config.time_slice_us) == (VJ_SCHEDULER_TIME_SLICE_US));
    REQUIRE_FALSE(config.preemptive);
    REQUIRE_FALSE(config.work_stealing);
    REQUIRE(config.deadlock_detection);
    REQUIRE((config.max_tasks) == (VJ_SCHEDULER_MAX_TASKS));
}

TEST_CASE("custom_config") {
    VjConcurrencyConfig const config = {
        .num_workers = 4,
        .default_stack_size = static_cast<size_t>(128) * 1024,
        .time_slice_us = 500,
        .preemptive = true,
        .work_stealing = true,
        .deadlock_detection = false,
        .max_tasks = 1000,
    };

    REQUIRE((config.num_workers) == (4));
    REQUIRE((config.default_stack_size) == (static_cast<size_t>(128) * 1024));
    REQUIRE(config.preemptive);
    REQUIRE(config.work_stealing);
    REQUIRE_FALSE(config.deadlock_detection);
}

// ============================================================================
// Scheduler Tests
// ============================================================================

TEST_CASE("scheduler_create") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    REQUIRE(sched->main_task);
    REQUIRE(sched->current_task);
    REQUIRE((sched->current_task) == (sched->main_task));
    REQUIRE((sched->stats.tasks_created) == (1));

    vj_scheduler_destroy(sched);
}

TEST_CASE("scheduler_create_with_config") {
    VjConcurrencyConfig config = vj_concurrency_default_config();
    config.num_workers = 2;
    config.default_stack_size = static_cast<size_t>(32) * 1024;

    VjScheduler* sched = vj_scheduler_create_with_config(nullptr, &config);
    REQUIRE(sched);
    REQUIRE((sched->config.num_workers) == (2));
    REQUIRE((sched->config.default_stack_size) == (static_cast<size_t>(32) * 1024));

    vj_scheduler_destroy(sched);
}

TEST_CASE("scheduler_start_stop") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    REQUIRE_FALSE(sched->running);
    
    REQUIRE(vj_scheduler_start(sched));
    REQUIRE(sched->running);
    
    vj_scheduler_stop(sched);
    REQUIRE_FALSE(sched->running);
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Task State Tests
// ============================================================================

TEST_CASE("task_states") {
    REQUIRE((VJ_TASK_CREATED) == (0));
    REQUIRE((VJ_TASK_READY) == (1));
    REQUIRE((VJ_TASK_RUNNING) == (2));
    REQUIRE((VJ_TASK_BLOCKED) == (3));
    REQUIRE((VJ_TASK_SLEEPING) == (4));
    REQUIRE((VJ_TASK_DEAD) == (5));
}

TEST_CASE("task_state_names") {
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_CREATED), "created") == 0);
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_READY), "ready") == 0);
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_RUNNING), "running") == 0);
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_BLOCKED), "blocked") == 0);
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_SLEEPING), "sleeping") == 0);
    REQUIRE(strcmp(vj_task_state_name(VJ_TASK_DEAD), "dead") == 0);
}

TEST_CASE("block_reason_names") {
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_NONE), "none") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_CHANNEL_SEND), "channel_send") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_CHANNEL_RECV), "channel_recv") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_MUTEX), "mutex") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_SEMAPHORE), "semaphore") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_BARRIER), "barrier") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_CONDVAR), "condvar") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_SLEEP), "sleep") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_JOIN), "join") == 0);
    REQUIRE(strcmp(vj_block_reason_name(VJ_BLOCK_IO), "io") == 0);
}

// ============================================================================
// Task Priority Tests
// ============================================================================

TEST_CASE("task_priorities") {
    REQUIRE((VJ_PRIORITY_LOW) == (0));
    REQUIRE((VJ_PRIORITY_NORMAL) == (1));
    REQUIRE((VJ_PRIORITY_HIGH) == (2));
    REQUIRE((VJ_PRIORITY_CRITICAL) == (3));
    REQUIRE((VJ_PRIORITY_LEVELS) == (4));
}

// ============================================================================
// Task Creation Tests
// ============================================================================

static VjValue dummy_task_func(VjTask* task, VjValue arg) {
    (void)task;
    return arg;
}

static VjValue small_int(int64_t value) {
    VjValue result;
    result.bits = UINT64_C(0x7FF8000000000000) |
                  (static_cast<uint64_t>(VJ_TAG_INT) << 48) |
                  (static_cast<uint64_t>(value) & UINT64_C(0x0000FFFFFFFFFFFF));
    return result;
}

static int64_t small_int_value(VjValue value) {
    int64_t result = static_cast<int64_t>(value.bits & UINT64_C(0x0000FFFFFFFFFFFF));
    if ((result & (INT64_C(1) << 47)) != 0) {
        result |= static_cast<int64_t>(UINT64_C(0xFFFF000000000000));
    }
    return result;
}

TEST_CASE("task_create") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    VjTask const* task = vj_task_create(sched, dummy_task_func, small_int(42));
    REQUIRE(task);
    REQUIRE((task->state) == (VJ_TASK_CREATED));
    REQUIRE((task->priority) == (VJ_PRIORITY_NORMAL));
    REQUIRE(task->context.stack_base);
    REQUIRE((task->context.stack_size) == (sched->config.default_stack_size));
    REQUIRE((sched->stats.tasks_created) == (2));  // main + this task
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_create_named") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    VjTask const* task = vj_task_create_named(sched, "worker", dummy_task_func, vj_value_null());
    REQUIRE(task);
    REQUIRE(task->name);
    REQUIRE(strcmp(task->name, "worker") == 0);
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_create_with_stack") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    VjTask const* task =
        vj_task_create_with_stack(sched, dummy_task_func, vj_value_null(), static_cast<size_t>(32) * 1024);
    REQUIRE(task);
    REQUIRE((task->context.stack_size) == (static_cast<size_t>(32) * 1024));
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_start") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    REQUIRE(task);
    REQUIRE((task->state) == (VJ_TASK_CREATED));
    
    REQUIRE(vj_task_start(task));
    REQUIRE((task->state) == (VJ_TASK_READY));
    
    // Starting again should fail
    REQUIRE_FALSE(vj_task_start(task));
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_set_priority") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    REQUIRE(task);
    REQUIRE((task->priority) == (VJ_PRIORITY_NORMAL));
    
    vj_task_set_priority(task, VJ_PRIORITY_HIGH);
    REQUIRE((task->priority) == (VJ_PRIORITY_HIGH));
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_get_state") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    REQUIRE(task);
    
    REQUIRE((vj_task_get_state(task)) == (VJ_TASK_CREATED));
    
    vj_task_start(task);
    REQUIRE((vj_task_get_state(task)) == (VJ_TASK_READY));
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("task_cancel") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    REQUIRE(task);
    vj_task_start(task);
    
    REQUIRE(vj_task_cancel(task));
    REQUIRE((task->state) == (VJ_TASK_DEAD));
    REQUIRE((sched->stats.tasks_failed) == (1));
    
    // Canceling again should fail
    REQUIRE_FALSE(vj_task_cancel(task));
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Mutex Tests
// ============================================================================

TEST_CASE("mutex_create") {
    VjMutex* m = vj_mutex_create();
    REQUIRE(m);
    REQUIRE_FALSE(m->locked);
    REQUIRE(m->owner == nullptr);
    REQUIRE_FALSE(m->recursive);
    
    vj_mutex_destroy(m);
}

TEST_CASE("mutex_create_recursive") {
    VjMutex* m = vj_mutex_create_recursive();
    REQUIRE(m);
    REQUIRE(m->recursive);
    
    vj_mutex_destroy(m);
}

TEST_CASE("mutex_try_lock") {
    VjMutex* m = vj_mutex_create();
    REQUIRE(m);
    
    REQUIRE(vj_mutex_try_lock(m));
    REQUIRE(m->locked);
    
    vj_mutex_unlock(m);
    REQUIRE_FALSE(m->locked);
    
    vj_mutex_destroy(m);
}

TEST_CASE("mutex_is_locked") {
    VjMutex* m = vj_mutex_create();
    REQUIRE(m);
    
    REQUIRE_FALSE(vj_mutex_is_locked(m));
    
    vj_mutex_try_lock(m);
    REQUIRE(vj_mutex_is_locked(m));
    
    vj_mutex_unlock(m);
    REQUIRE_FALSE(vj_mutex_is_locked(m));
    
    vj_mutex_destroy(m);
}

// ============================================================================
// Semaphore Tests
// ============================================================================

TEST_CASE("semaphore_create") {
    VjSemaphore* sem = vj_semaphore_create(5);
    REQUIRE(sem);
    REQUIRE((sem->count) == (5));
    REQUIRE((sem->max_count) == (INT32_MAX));
    
    vj_semaphore_destroy(sem);
}

TEST_CASE("semaphore_create_bounded") {
    VjSemaphore* sem = vj_semaphore_create_bounded(3, 10);
    REQUIRE(sem);
    REQUIRE((sem->count) == (3));
    REQUIRE((sem->max_count) == (10));
    
    vj_semaphore_destroy(sem);
}

TEST_CASE("semaphore_try_wait") {
    VjSemaphore* sem = vj_semaphore_create(2);
    REQUIRE(sem);
    
    REQUIRE(vj_semaphore_try_wait(sem));
    REQUIRE((sem->count) == (1));
    
    REQUIRE(vj_semaphore_try_wait(sem));
    REQUIRE((sem->count) == (0));
    
    REQUIRE_FALSE(vj_semaphore_try_wait(sem));
    REQUIRE((sem->count) == (0));
    
    vj_semaphore_destroy(sem);
}

TEST_CASE("semaphore_signal") {
    VjSemaphore* sem = vj_semaphore_create(0);
    REQUIRE(sem);
    
    vj_semaphore_signal(sem);
    REQUIRE((sem->count) == (1));
    
    vj_semaphore_signal(sem);
    REQUIRE((sem->count) == (2));
    
    vj_semaphore_destroy(sem);
}

TEST_CASE("semaphore_get_count") {
    VjSemaphore* sem = vj_semaphore_create(10);
    REQUIRE(sem);
    
    REQUIRE((vj_semaphore_get_count(sem)) == (10));
    
    vj_semaphore_try_wait(sem);
    REQUIRE((vj_semaphore_get_count(sem)) == (9));
    
    vj_semaphore_destroy(sem);
}

// ============================================================================
// Barrier Tests
// ============================================================================

TEST_CASE("barrier_create") {
    VjBarrier* b = vj_barrier_create(5);
    REQUIRE(b);
    REQUIRE((b->count) == (5));
    REQUIRE((b->waiting) == (0));
    
    vj_barrier_destroy(b);
}

TEST_CASE("barrier_reset") {
    VjBarrier* b = vj_barrier_create(5);
    REQUIRE(b);
    
    vj_barrier_reset(b, 10);
    REQUIRE((b->count) == (10));
    REQUIRE((b->waiting) == (0));
    
    vj_barrier_destroy(b);
}

// ============================================================================
// Condition Variable Tests
// ============================================================================

TEST_CASE("condvar_create") {
    VjCondVar* cv = vj_condvar_create();
    REQUIRE(cv);
    REQUIRE(cv->waiters == nullptr);
    
    vj_condvar_destroy(cv);
}

// ============================================================================
// Wait Group Tests
// ============================================================================

TEST_CASE("waitgroup_create") {
    VjWaitGroup* wg = vj_waitgroup_create();
    REQUIRE(wg);
    REQUIRE((wg->count) == (0));
    
    vj_waitgroup_destroy(wg);
}

TEST_CASE("waitgroup_add") {
    VjWaitGroup* wg = vj_waitgroup_create();
    REQUIRE(wg);
    
    vj_waitgroup_add(wg, 3);
    REQUIRE((wg->count) == (3));
    
    vj_waitgroup_add(wg, 2);
    REQUIRE((wg->count) == (5));
    
    vj_waitgroup_destroy(wg);
}

TEST_CASE("waitgroup_done") {
    VjWaitGroup* wg = vj_waitgroup_create();
    REQUIRE(wg);
    
    vj_waitgroup_add(wg, 3);
    REQUIRE((wg->count) == (3));
    
    vj_waitgroup_done(wg);
    REQUIRE((wg->count) == (2));
    
    vj_waitgroup_done(wg);
    REQUIRE((wg->count) == (1));
    
    vj_waitgroup_destroy(wg);
}

// ============================================================================
// Channel Tests
// ============================================================================

TEST_CASE("channel_create") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjChannel* chan = vj_channel_create(sched);
    REQUIRE(chan);
    REQUIRE((chan->state) == (VJ_CHANNEL_OPEN));
    REQUIRE((chan->capacity) == (0));  // Unbuffered
    REQUIRE((chan->count) == (0));
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST_CASE("channel_create_buffered") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjChannel* chan = vj_channel_create_buffered(sched, 10);
    REQUIRE(chan);
    REQUIRE((chan->capacity) == (10));
    REQUIRE((vj_channel_capacity(chan)) == (10));
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST_CASE("channel_close") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjChannel* chan = vj_channel_create(sched);
    REQUIRE(chan);
    
    REQUIRE_FALSE(vj_channel_is_closed(chan));
    
    vj_channel_close(chan);
    REQUIRE(vj_channel_is_closed(chan));
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

static void assert_buffered_channel_values(VjChannel* chan) {
    REQUIRE(vj_channel_try_send(chan, small_int(1)));
    REQUIRE((vj_channel_len(chan)) == (1));
    REQUIRE(vj_channel_try_send(chan, small_int(2)));
    REQUIRE((vj_channel_len(chan)) == (2));

    VjValue val;
    REQUIRE(vj_channel_try_recv(chan, &val));
    REQUIRE((small_int_value(val)) == (1));
    REQUIRE((vj_channel_len(chan)) == (1));
    REQUIRE(vj_channel_try_recv(chan, &val));
    REQUIRE((small_int_value(val)) == (2));
    REQUIRE((vj_channel_len(chan)) == (0));
}

TEST_CASE("channel_buffered_send_recv") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    VjChannel* chan = vj_channel_create_buffered(sched, 3);
    REQUIRE(chan);

    assert_buffered_channel_values(chan);

    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST_CASE("channel_len_capacity") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    VjChannel* chan = vj_channel_create_buffered(sched, 5);
    REQUIRE(chan);
    
    REQUIRE((vj_channel_len(chan)) == (0));
    REQUIRE((vj_channel_capacity(chan)) == (5));
    
    vj_channel_try_send(chan, small_int(1));
    vj_channel_try_send(chan, small_int(2));
    
    REQUIRE((vj_channel_len(chan)) == (2));
    REQUIRE((vj_channel_capacity(chan)) == (5));
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("stats_initial") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);

    VjConcurrencyStats const* stats = vj_scheduler_get_stats(sched);
    REQUIRE(stats);
    REQUIRE((stats->tasks_created) == (1));  // main task
    REQUIRE((stats->tasks_completed) == (0));
    REQUIRE((stats->context_switches) == (0));
    
    vj_scheduler_destroy(sched);
}

TEST_CASE("stats_reset") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    // Create some tasks
    vj_task_create(sched, dummy_task_func, vj_value_null());
    vj_task_create(sched, dummy_task_func, vj_value_null());
    
    REQUIRE((sched->stats.tasks_created) == (3));
    
    vj_scheduler_reset_stats(sched);
    REQUIRE((sched->stats.tasks_created) == (0));
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Stack Size Limits Tests
// ============================================================================

TEST_CASE("stack_size_limits") {
    REQUIRE((VJ_TASK_STACK_SIZE_MIN) == (static_cast<size_t>(8) * 1024));
    REQUIRE((VJ_TASK_STACK_SIZE_DEFAULT) == (static_cast<size_t>(64) * 1024));
    REQUIRE((VJ_TASK_STACK_SIZE_MAX) == (static_cast<size_t>(1024) * 1024));
}

TEST_CASE("channel_buffer_limits") {
    REQUIRE((VJ_CHANNEL_BUFFER_DEFAULT) == (0));
    REQUIRE((VJ_CHANNEL_BUFFER_MAX) == (4096));
}

// ============================================================================
// Deadlock Detection Tests
// ============================================================================

TEST_CASE("deadlock_detection") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    // With no blocked tasks, should return 0
    int const deadlocks = vj_scheduler_detect_deadlocks(sched);
    REQUIRE((deadlocks) == (0));
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// GC Integration Tests
// ============================================================================

TEST_CASE("gc_pause_resume") {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    REQUIRE(sched);
    
    REQUIRE_FALSE(sched->gc_pause_requested);
    
    vj_scheduler_gc_pause(sched);
    REQUIRE(sched->gc_pause_requested);
    
    vj_scheduler_gc_resume(sched);
    REQUIRE_FALSE(sched->gc_pause_requested);
    
    vj_scheduler_destroy(sched);
}

