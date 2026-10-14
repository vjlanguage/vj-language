/**
 * @file test_concurrency.cpp
 * @brief Comprehensive tests for VJ Concurrency System
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/concurrency.hpp"
#include "vj/value.hpp"



// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    fflush(stdout); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        tests_failed++; \
        tests_passed--; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_TRUE(x) ASSERT((x))
#define ASSERT_FALSE(x) ASSERT(!(x))
#define ASSERT_NULL(x) ASSERT((x) == nullptr)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(default_config) {
    VjConcurrencyConfig const config = vj_concurrency_default_config();

    ASSERT_EQ(config.num_workers, 1);
    ASSERT_EQ(config.default_stack_size, VJ_TASK_STACK_SIZE_DEFAULT);
    ASSERT_EQ(config.time_slice_us, VJ_SCHEDULER_TIME_SLICE_US);
    ASSERT_FALSE(config.preemptive);
    ASSERT_FALSE(config.work_stealing);
    ASSERT_TRUE(config.deadlock_detection);
    ASSERT_EQ(config.max_tasks, VJ_SCHEDULER_MAX_TASKS);
}

TEST(custom_config) {
    VjConcurrencyConfig const config = {
        .num_workers = 4,
        .default_stack_size = static_cast<size_t>(128) * 1024,
        .time_slice_us = 500,
        .preemptive = true,
        .work_stealing = true,
        .deadlock_detection = false,
        .max_tasks = 1000,
    };

    ASSERT_EQ(config.num_workers, 4);
    ASSERT_EQ(config.default_stack_size, static_cast<size_t>(128) * 1024);
    ASSERT_TRUE(config.preemptive);
    ASSERT_TRUE(config.work_stealing);
    ASSERT_FALSE(config.deadlock_detection);
}

// ============================================================================
// Scheduler Tests
// ============================================================================

TEST(scheduler_create) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    ASSERT_NOT_NULL(sched->main_task);
    ASSERT_NOT_NULL(sched->current_task);
    ASSERT_EQ(sched->current_task, sched->main_task);
    ASSERT_EQ(sched->stats.tasks_created, 1);

    vj_scheduler_destroy(sched);
}

TEST(scheduler_create_with_config) {
    VjConcurrencyConfig config = vj_concurrency_default_config();
    config.num_workers = 2;
    config.default_stack_size = static_cast<size_t>(32) * 1024;

    VjScheduler* sched = vj_scheduler_create_with_config(nullptr, &config);
    ASSERT_NOT_NULL(sched);
    ASSERT_EQ(sched->config.num_workers, 2);
    ASSERT_EQ(sched->config.default_stack_size, static_cast<size_t>(32) * 1024);

    vj_scheduler_destroy(sched);
}

TEST(scheduler_start_stop) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    ASSERT_FALSE(sched->running);
    
    ASSERT_TRUE(vj_scheduler_start(sched));
    ASSERT_TRUE(sched->running);
    
    vj_scheduler_stop(sched);
    ASSERT_FALSE(sched->running);
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Task State Tests
// ============================================================================

TEST(task_states) {
    ASSERT_EQ(VJ_TASK_CREATED, 0);
    ASSERT_EQ(VJ_TASK_READY, 1);
    ASSERT_EQ(VJ_TASK_RUNNING, 2);
    ASSERT_EQ(VJ_TASK_BLOCKED, 3);
    ASSERT_EQ(VJ_TASK_SLEEPING, 4);
    ASSERT_EQ(VJ_TASK_DEAD, 5);
}

TEST(task_state_names) {
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_CREATED), "created") == 0);
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_READY), "ready") == 0);
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_RUNNING), "running") == 0);
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_BLOCKED), "blocked") == 0);
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_SLEEPING), "sleeping") == 0);
    ASSERT_TRUE(strcmp(vj_task_state_name(VJ_TASK_DEAD), "dead") == 0);
}

TEST(block_reason_names) {
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_NONE), "none") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_CHANNEL_SEND), "channel_send") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_CHANNEL_RECV), "channel_recv") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_MUTEX), "mutex") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_SEMAPHORE), "semaphore") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_BARRIER), "barrier") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_CONDVAR), "condvar") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_SLEEP), "sleep") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_JOIN), "join") == 0);
    ASSERT_TRUE(strcmp(vj_block_reason_name(VJ_BLOCK_IO), "io") == 0);
}

// ============================================================================
// Task Priority Tests
// ============================================================================

TEST(task_priorities) {
    ASSERT_EQ(VJ_PRIORITY_LOW, 0);
    ASSERT_EQ(VJ_PRIORITY_NORMAL, 1);
    ASSERT_EQ(VJ_PRIORITY_HIGH, 2);
    ASSERT_EQ(VJ_PRIORITY_CRITICAL, 3);
    ASSERT_EQ(VJ_PRIORITY_LEVELS, 4);
}

// ============================================================================
// Task Creation Tests
// ============================================================================

static VjValue dummy_task_func(VjTask* task, VjValue arg) {
    (void)task;
    return arg;
}

TEST(task_create) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    VjTask const* task = vj_task_create(sched, dummy_task_func, vj_value_int(42));
    ASSERT_NOT_NULL(task);
    ASSERT_EQ(task->state, VJ_TASK_CREATED);
    ASSERT_EQ(task->priority, VJ_PRIORITY_NORMAL);
    ASSERT_NOT_NULL(task->context.stack_base);
    ASSERT_EQ(task->context.stack_size, sched->config.default_stack_size);
    ASSERT_EQ(sched->stats.tasks_created, 2);  // main + this task
    
    vj_scheduler_destroy(sched);
}

TEST(task_create_named) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    VjTask const* task = vj_task_create_named(sched, "worker", dummy_task_func, vj_value_null());
    ASSERT_NOT_NULL(task);
    ASSERT_NOT_NULL(task->name);
    ASSERT_TRUE(strcmp(task->name, "worker") == 0);
    
    vj_scheduler_destroy(sched);
}

TEST(task_create_with_stack) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    VjTask const* task =
        vj_task_create_with_stack(sched, dummy_task_func, vj_value_null(), static_cast<size_t>(32) * 1024);
    ASSERT_NOT_NULL(task);
    ASSERT_EQ(task->context.stack_size, static_cast<size_t>(32) * 1024);
    
    vj_scheduler_destroy(sched);
}

TEST(task_start) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    ASSERT_NOT_NULL(task);
    ASSERT_EQ(task->state, VJ_TASK_CREATED);
    
    ASSERT_TRUE(vj_task_start(task));
    ASSERT_EQ(task->state, VJ_TASK_READY);
    
    // Starting again should fail
    ASSERT_FALSE(vj_task_start(task));
    
    vj_scheduler_destroy(sched);
}

TEST(task_set_priority) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    ASSERT_NOT_NULL(task);
    ASSERT_EQ(task->priority, VJ_PRIORITY_NORMAL);
    
    vj_task_set_priority(task, VJ_PRIORITY_HIGH);
    ASSERT_EQ(task->priority, VJ_PRIORITY_HIGH);
    
    vj_scheduler_destroy(sched);
}

TEST(task_get_state) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    ASSERT_NOT_NULL(task);
    
    ASSERT_EQ(vj_task_get_state(task), VJ_TASK_CREATED);
    
    vj_task_start(task);
    ASSERT_EQ(vj_task_get_state(task), VJ_TASK_READY);
    
    vj_scheduler_destroy(sched);
}

TEST(task_cancel) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjTask* task = vj_task_create(sched, dummy_task_func, vj_value_null());
    ASSERT_NOT_NULL(task);
    vj_task_start(task);
    
    ASSERT_TRUE(vj_task_cancel(task));
    ASSERT_EQ(task->state, VJ_TASK_DEAD);
    ASSERT_EQ(sched->stats.tasks_failed, 1);
    
    // Canceling again should fail
    ASSERT_FALSE(vj_task_cancel(task));
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Mutex Tests
// ============================================================================

TEST(mutex_create) {
    VjMutex* m = vj_mutex_create();
    ASSERT_NOT_NULL(m);
    ASSERT_FALSE(m->locked);
    ASSERT_NULL(m->owner);
    ASSERT_FALSE(m->recursive);
    
    vj_mutex_destroy(m);
}

TEST(mutex_create_recursive) {
    VjMutex* m = vj_mutex_create_recursive();
    ASSERT_NOT_NULL(m);
    ASSERT_TRUE(m->recursive);
    
    vj_mutex_destroy(m);
}

TEST(mutex_try_lock) {
    VjMutex* m = vj_mutex_create();
    ASSERT_NOT_NULL(m);
    
    ASSERT_TRUE(vj_mutex_try_lock(m));
    ASSERT_TRUE(m->locked);
    
    vj_mutex_unlock(m);
    ASSERT_FALSE(m->locked);
    
    vj_mutex_destroy(m);
}

TEST(mutex_is_locked) {
    VjMutex* m = vj_mutex_create();
    ASSERT_NOT_NULL(m);
    
    ASSERT_FALSE(vj_mutex_is_locked(m));
    
    vj_mutex_try_lock(m);
    ASSERT_TRUE(vj_mutex_is_locked(m));
    
    vj_mutex_unlock(m);
    ASSERT_FALSE(vj_mutex_is_locked(m));
    
    vj_mutex_destroy(m);
}

// ============================================================================
// Semaphore Tests
// ============================================================================

TEST(semaphore_create) {
    VjSemaphore* sem = vj_semaphore_create(5);
    ASSERT_NOT_NULL(sem);
    ASSERT_EQ(sem->count, 5);
    ASSERT_EQ(sem->max_count, INT32_MAX);
    
    vj_semaphore_destroy(sem);
}

TEST(semaphore_create_bounded) {
    VjSemaphore* sem = vj_semaphore_create_bounded(3, 10);
    ASSERT_NOT_NULL(sem);
    ASSERT_EQ(sem->count, 3);
    ASSERT_EQ(sem->max_count, 10);
    
    vj_semaphore_destroy(sem);
}

TEST(semaphore_try_wait) {
    VjSemaphore* sem = vj_semaphore_create(2);
    ASSERT_NOT_NULL(sem);
    
    ASSERT_TRUE(vj_semaphore_try_wait(sem));
    ASSERT_EQ(sem->count, 1);
    
    ASSERT_TRUE(vj_semaphore_try_wait(sem));
    ASSERT_EQ(sem->count, 0);
    
    ASSERT_FALSE(vj_semaphore_try_wait(sem));
    ASSERT_EQ(sem->count, 0);
    
    vj_semaphore_destroy(sem);
}

TEST(semaphore_signal) {
    VjSemaphore* sem = vj_semaphore_create(0);
    ASSERT_NOT_NULL(sem);
    
    vj_semaphore_signal(sem);
    ASSERT_EQ(sem->count, 1);
    
    vj_semaphore_signal(sem);
    ASSERT_EQ(sem->count, 2);
    
    vj_semaphore_destroy(sem);
}

TEST(semaphore_get_count) {
    VjSemaphore* sem = vj_semaphore_create(10);
    ASSERT_NOT_NULL(sem);
    
    ASSERT_EQ(vj_semaphore_get_count(sem), 10);
    
    vj_semaphore_try_wait(sem);
    ASSERT_EQ(vj_semaphore_get_count(sem), 9);
    
    vj_semaphore_destroy(sem);
}

// ============================================================================
// Barrier Tests
// ============================================================================

TEST(barrier_create) {
    VjBarrier* b = vj_barrier_create(5);
    ASSERT_NOT_NULL(b);
    ASSERT_EQ(b->count, 5);
    ASSERT_EQ(b->waiting, 0);
    
    vj_barrier_destroy(b);
}

TEST(barrier_reset) {
    VjBarrier* b = vj_barrier_create(5);
    ASSERT_NOT_NULL(b);
    
    vj_barrier_reset(b, 10);
    ASSERT_EQ(b->count, 10);
    ASSERT_EQ(b->waiting, 0);
    
    vj_barrier_destroy(b);
}

// ============================================================================
// Condition Variable Tests
// ============================================================================

TEST(condvar_create) {
    VjCondVar* cv = vj_condvar_create();
    ASSERT_NOT_NULL(cv);
    ASSERT_NULL(cv->waiters);
    
    vj_condvar_destroy(cv);
}

// ============================================================================
// Wait Group Tests
// ============================================================================

TEST(waitgroup_create) {
    VjWaitGroup* wg = vj_waitgroup_create();
    ASSERT_NOT_NULL(wg);
    ASSERT_EQ(wg->count, 0);
    
    vj_waitgroup_destroy(wg);
}

TEST(waitgroup_add) {
    VjWaitGroup* wg = vj_waitgroup_create();
    ASSERT_NOT_NULL(wg);
    
    vj_waitgroup_add(wg, 3);
    ASSERT_EQ(wg->count, 3);
    
    vj_waitgroup_add(wg, 2);
    ASSERT_EQ(wg->count, 5);
    
    vj_waitgroup_destroy(wg);
}

TEST(waitgroup_done) {
    VjWaitGroup* wg = vj_waitgroup_create();
    ASSERT_NOT_NULL(wg);
    
    vj_waitgroup_add(wg, 3);
    ASSERT_EQ(wg->count, 3);
    
    vj_waitgroup_done(wg);
    ASSERT_EQ(wg->count, 2);
    
    vj_waitgroup_done(wg);
    ASSERT_EQ(wg->count, 1);
    
    vj_waitgroup_destroy(wg);
}

// ============================================================================
// Channel Tests
// ============================================================================

TEST(channel_create) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjChannel* chan = vj_channel_create(sched);
    ASSERT_NOT_NULL(chan);
    ASSERT_EQ(chan->state, VJ_CHANNEL_OPEN);
    ASSERT_EQ(chan->capacity, 0);  // Unbuffered
    ASSERT_EQ(chan->count, 0);
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST(channel_create_buffered) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjChannel* chan = vj_channel_create_buffered(sched, 10);
    ASSERT_NOT_NULL(chan);
    ASSERT_EQ(chan->capacity, 10);
    ASSERT_EQ(vj_channel_capacity(chan), 10);
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST(channel_close) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjChannel* chan = vj_channel_create(sched);
    ASSERT_NOT_NULL(chan);
    
    ASSERT_FALSE(vj_channel_is_closed(chan));
    
    vj_channel_close(chan);
    ASSERT_TRUE(vj_channel_is_closed(chan));
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

static void assert_buffered_channel_values(VjChannel* chan) {
    ASSERT_TRUE(vj_channel_try_send(chan, vj_value_int(1)));
    ASSERT_EQ(vj_channel_len(chan), 1);
    ASSERT_TRUE(vj_channel_try_send(chan, vj_value_int(2)));
    ASSERT_EQ(vj_channel_len(chan), 2);

    VjValue val;
    ASSERT_TRUE(vj_channel_try_recv(chan, &val));
    ASSERT_EQ(vj_as_int(val), 1);
    ASSERT_EQ(vj_channel_len(chan), 1);
    ASSERT_TRUE(vj_channel_try_recv(chan, &val));
    ASSERT_EQ(vj_as_int(val), 2);
    ASSERT_EQ(vj_channel_len(chan), 0);
}

TEST(channel_buffered_send_recv) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    VjChannel* chan = vj_channel_create_buffered(sched, 3);
    ASSERT_NOT_NULL(chan);

    assert_buffered_channel_values(chan);

    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

TEST(channel_len_capacity) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    VjChannel* chan = vj_channel_create_buffered(sched, 5);
    ASSERT_NOT_NULL(chan);
    
    ASSERT_EQ(vj_channel_len(chan), 0);
    ASSERT_EQ(vj_channel_capacity(chan), 5);
    
    vj_channel_try_send(chan, vj_value_int(1));
    vj_channel_try_send(chan, vj_value_int(2));
    
    ASSERT_EQ(vj_channel_len(chan), 2);
    ASSERT_EQ(vj_channel_capacity(chan), 5);
    
    vj_channel_destroy(chan);
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_initial) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);

    VjConcurrencyStats const* stats = vj_scheduler_get_stats(sched);
    ASSERT_NOT_NULL(stats);
    ASSERT_EQ(stats->tasks_created, 1);  // main task
    ASSERT_EQ(stats->tasks_completed, 0);
    ASSERT_EQ(stats->context_switches, 0);
    
    vj_scheduler_destroy(sched);
}

TEST(stats_reset) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    // Create some tasks
    vj_task_create(sched, dummy_task_func, vj_value_null());
    vj_task_create(sched, dummy_task_func, vj_value_null());
    
    ASSERT_EQ(sched->stats.tasks_created, 3);
    
    vj_scheduler_reset_stats(sched);
    ASSERT_EQ(sched->stats.tasks_created, 0);
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Stack Size Limits Tests
// ============================================================================

TEST(stack_size_limits) {
    ASSERT_EQ(VJ_TASK_STACK_SIZE_MIN, static_cast<size_t>(8) * 1024);
    ASSERT_EQ(VJ_TASK_STACK_SIZE_DEFAULT, static_cast<size_t>(64) * 1024);
    ASSERT_EQ(VJ_TASK_STACK_SIZE_MAX, static_cast<size_t>(1024) * 1024);
}

TEST(channel_buffer_limits) {
    ASSERT_EQ(VJ_CHANNEL_BUFFER_DEFAULT, 0);
    ASSERT_EQ(VJ_CHANNEL_BUFFER_MAX, 4096);
}

// ============================================================================
// Deadlock Detection Tests
// ============================================================================

TEST(deadlock_detection) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    // With no blocked tasks, should return 0
    int const deadlocks = vj_scheduler_detect_deadlocks(sched);
    ASSERT_EQ(deadlocks, 0);
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// GC Integration Tests
// ============================================================================

TEST(gc_pause_resume) {
    VjScheduler* sched = vj_scheduler_create(nullptr);
    ASSERT_NOT_NULL(sched);
    
    ASSERT_FALSE(sched->gc_pause_requested);
    
    vj_scheduler_gc_pause(sched);
    ASSERT_TRUE(sched->gc_pause_requested);
    
    vj_scheduler_gc_resume(sched);
    ASSERT_FALSE(sched->gc_pause_requested);
    
    vj_scheduler_destroy(sched);
}

// ============================================================================
// Test Main
// ============================================================================

static void run_concurrency_setup_tests(void) {
    RUN_TEST(default_config);
    RUN_TEST(custom_config);
    RUN_TEST(scheduler_create);
    RUN_TEST(scheduler_create_with_config);
    RUN_TEST(scheduler_start_stop);
    RUN_TEST(task_states);
    RUN_TEST(task_state_names);
    RUN_TEST(block_reason_names);
    RUN_TEST(task_priorities);
}

static void run_concurrency_task_tests(void) {
    RUN_TEST(task_create);
    RUN_TEST(task_create_named);
    RUN_TEST(task_create_with_stack);
    RUN_TEST(task_start);
    RUN_TEST(task_set_priority);
    RUN_TEST(task_get_state);
    RUN_TEST(task_cancel);
    RUN_TEST(mutex_create);
    RUN_TEST(mutex_create_recursive);
    RUN_TEST(mutex_try_lock);
    RUN_TEST(mutex_is_locked);
}

static void run_concurrency_sync_tests(void) {
    RUN_TEST(semaphore_create);
    RUN_TEST(semaphore_create_bounded);
    RUN_TEST(semaphore_try_wait);
    RUN_TEST(semaphore_signal);
    RUN_TEST(semaphore_get_count);
    RUN_TEST(barrier_create);
    RUN_TEST(barrier_reset);
    RUN_TEST(condvar_create);
    RUN_TEST(waitgroup_create);
    RUN_TEST(waitgroup_add);
    RUN_TEST(waitgroup_done);
}

static void run_concurrency_channel_tests(void) {
    RUN_TEST(channel_create);
    RUN_TEST(channel_create_buffered);
    RUN_TEST(channel_close);
    RUN_TEST(channel_buffered_send_recv);
    RUN_TEST(channel_len_capacity);
    RUN_TEST(stats_initial);
    RUN_TEST(stats_reset);
    RUN_TEST(stack_size_limits);
    RUN_TEST(channel_buffer_limits);
    RUN_TEST(deadlock_detection);
    RUN_TEST(gc_pause_resume);
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    printf("\n");
    printf("================================================\n");
    printf("     VJ Language Concurrency System Tests\n");
    printf("================================================\n\n");
    
    run_concurrency_setup_tests();
    run_concurrency_task_tests();
    run_concurrency_sync_tests();
    run_concurrency_channel_tests();

    // Summary
    printf("================================================\n");
    printf("                  Summary\n");
    printf("================================================\n");
    printf("  Tests run:    %d\n", tests_run);
    printf("  Tests passed: %d\n", tests_passed);
    printf("  Tests failed: %d\n", tests_failed);
    printf("================================================\n\n");
    
    return tests_failed > 0 ? 1 : 0;
}
