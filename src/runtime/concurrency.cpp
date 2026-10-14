/**
 * @file concurrency.cpp
 * @brief VJ Language Concurrency Implementation
 * 
 * Implements green threads, scheduler, channels, and synchronization.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/concurrency.hpp"
#include "vj/vm.hpp"
#include "vj/value.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdint>


#ifdef __APPLE__
#include <mach/mach_time.h>
#elif defined(_WIN32)
#include <windows.h>
#else
#include <ctime>
#endif
namespace vj::runtime {

// forward declarations from concurrency_impl.hpp
VjConcurrencyConfig concurrency_default_config_impl(void);
VjScheduler* scheduler_create_impl(VjVM* vm);
VjScheduler* scheduler_create_with_config_impl(VjVM* vm, VjConcurrencyConfig* config);
void scheduler_destroy_impl(VjScheduler* sched);
bool scheduler_start_impl(VjScheduler* sched);
void scheduler_stop_impl(VjScheduler* sched);
void scheduler_run_impl(VjScheduler* sched);
bool scheduler_step_impl(VjScheduler* sched);
VjTask* task_create_impl(VjScheduler* sched, VjTaskFunc* func, VjValue arg);
VjTask* task_create_with_stack_impl(VjScheduler* sched, VjTaskFunc* func, VjValue arg, size_t stack_size);
VjTask* task_create_named_impl(VjScheduler* sched, const char* name, VjTaskFunc* func, VjValue arg);
bool task_start_impl(VjTask* task);
void task_yield_impl(void);
void task_sleep_ms_impl(uint64_t milliseconds);
void task_sleep_ns_impl(uint64_t nanoseconds);
VjTask* task_current_impl(void);
VjTask* task_get_impl(VjScheduler* sched, uint64_t id);
VjValue task_join_impl(VjTask* task);
bool task_cancel_impl(VjTask* task);
void task_set_priority_impl(VjTask* task, VjTaskPriority priority);
VjTaskState task_get_state_impl(VjTask* task);
VjValue task_get_result_impl(VjTask* task);
VjChannel* channel_create_impl(VjScheduler* sched);
VjChannel* channel_create_buffered_impl(VjScheduler* sched, size_t capacity);
void channel_close_impl(VjChannel* chan);
void channel_destroy_impl(VjChannel* chan);
bool channel_send_impl(VjChannel* chan, VjValue value);
bool channel_try_send_impl(VjChannel* chan, VjValue value);
bool channel_send_timeout_impl(VjChannel* chan, VjValue value, uint64_t timeout_ms);
VjValue channel_recv_impl(VjChannel* chan);
bool channel_try_recv_impl(VjChannel* chan, VjValue* out);
bool channel_recv_timeout_impl(VjChannel* chan, VjValue* out, uint64_t timeout_ms);
bool channel_is_closed_impl(VjChannel* chan);
size_t channel_len_impl(VjChannel* chan);
size_t channel_capacity_impl(VjChannel* chan);
int channel_select_impl(VjSelectCase* cases, size_t count, uint64_t timeout_ms);
int channel_select_default_impl(VjSelectCase* cases, size_t count);
VjMutex* mutex_create_impl(void);
VjMutex* mutex_create_recursive_impl(void);
void mutex_destroy_impl(VjMutex* mutex);
void mutex_lock_impl(VjMutex* mutex);
bool mutex_try_lock_impl(VjMutex* mutex);
bool mutex_lock_timeout_impl(VjMutex* mutex, uint64_t timeout_ms);
void mutex_unlock_impl(VjMutex* mutex);
bool mutex_is_locked_impl(VjMutex* mutex);
VjSemaphore* semaphore_create_impl(int32_t initial_count);
VjSemaphore* semaphore_create_bounded_impl(int32_t initial_count, int32_t max_count);
void semaphore_destroy_impl(VjSemaphore* sem);
void semaphore_wait_impl(VjSemaphore* sem);
bool semaphore_try_wait_impl(VjSemaphore* sem);
bool semaphore_wait_timeout_impl(VjSemaphore* sem, uint64_t timeout_ms);
void semaphore_signal_impl(VjSemaphore* sem);
int32_t semaphore_get_count_impl(VjSemaphore* sem);
VjBarrier* barrier_create_impl(uint32_t count);
void barrier_destroy_impl(VjBarrier* barrier);
void barrier_wait_impl(VjBarrier* barrier);
void barrier_reset_impl(VjBarrier* barrier, uint32_t count);
VjCondVar* condvar_create_impl(void);
void condvar_destroy_impl(VjCondVar* cv);
void condvar_wait_impl(VjCondVar* cv, VjMutex* mutex);
bool condvar_wait_timeout_impl(VjCondVar* cv, VjMutex* mutex, uint64_t timeout_ms);
void condvar_signal_impl(VjCondVar* cv);
void condvar_broadcast_impl(VjCondVar* cv);
VjWaitGroup* waitgroup_create_impl(void);
void waitgroup_destroy_impl(VjWaitGroup* wg);
void waitgroup_add_impl(VjWaitGroup* wg, int32_t delta);
void waitgroup_done_impl(VjWaitGroup* wg);
void waitgroup_wait_impl(VjWaitGroup* wg);
void scheduler_gc_pause_impl(VjScheduler* sched);
void scheduler_gc_resume_impl(VjScheduler* sched);
void task_gc_safepoint_impl(VjTask* task);
void task_add_gc_root_impl(VjTask* task, void* root);
void task_remove_gc_root_impl(VjTask* task, void* root);
void scheduler_mark_roots_impl(VjScheduler* sched);
VjConcurrencyStats* scheduler_get_stats_impl(VjScheduler* sched);
void scheduler_reset_stats_impl(VjScheduler* sched);
void scheduler_print_stats_impl(VjScheduler* sched, FILE* output);
int scheduler_detect_deadlocks_impl(VjScheduler* sched);
void scheduler_dump_impl(VjScheduler* sched, FILE* output);
void task_dump_impl(VjTask* task, FILE* output);
const char* task_state_name_impl(VjTaskState state);
const char* block_reason_name_impl(VjBlockReason reason);



// ============================================================================
// Platform-Specific Context Switching
// ============================================================================

// Thread-local storage for current task
#ifdef _WIN32
static __declspec(thread) VjTask* tls_current_task = nullptr;
static __declspec(thread) VjScheduler* tls_scheduler = nullptr;
#else
static __thread VjTask* tls_current_task = nullptr;
static __thread VjScheduler* tls_scheduler = nullptr;
#endif

// ============================================================================
// Time Utilities
// ============================================================================

static uint64_t get_time_ns(void) {
#ifdef __APPLE__
    static mach_timebase_info_data_t timebase = {};
    if (timebase.denom == 0) {
        mach_timebase_info(&timebase);
    }
    return mach_absolute_time() * timebase.numer / timebase.denom;
#elif defined(_WIN32)
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)(counter.QuadPart * 1000000000ULL / freq.QuadPart);
#else
    struct timespec ts;
    // POSIX monotonic clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

// ============================================================================
// Default Configuration
// ============================================================================

VjConcurrencyConfig concurrency_default_config_impl(void) {
    VjConcurrencyConfig config = {
        .num_workers = 1,  // Single-threaded by default
        .default_stack_size = VJ_TASK_STACK_SIZE_DEFAULT,
        .time_slice_us = VJ_SCHEDULER_TIME_SLICE_US,
        .preemptive = false,  // Cooperative by default
        .work_stealing = false,
        .deadlock_detection = true,
        .max_tasks = VJ_SCHEDULER_MAX_TASKS,
    };
    return config;
}

// ============================================================================
// Internal Mutex (platform wrapper)
// ============================================================================

struct InternalMutex {
#ifdef _WIN32
    CRITICAL_SECTION cs;
#else
    // pthread types are supplied by the platform SDK's public pthread API.
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_mutex_t mutex;
#endif
};





// ============================================================================
// Ready Queue Operations
// ============================================================================

static void ready_queue_init(VjReadyQueue* q) {
    memset(q, 0, sizeof(VjReadyQueue));
}

static void ready_queue_push(VjReadyQueue* q, VjTask* task) {
    int prio = task->priority;
    prio = std::max(prio, 0);
    if (prio >= VJ_PRIORITY_LEVELS) prio = VJ_PRIORITY_LEVELS - 1;
    
    task->next_ready = nullptr;
    task->prev_ready = q->tail[prio];
    
    if (q->tail[prio]) {
        q->tail[prio]->next_ready = task;
    } else {
        q->head[prio] = task;
    }
    q->tail[prio] = task;
    q->count[prio]++;
    q->total_count++;
}

static VjTask* ready_queue_pop(VjReadyQueue* q) {
    // Pop from highest priority with tasks
    for (int prio = VJ_PRIORITY_LEVELS - 1; prio >= 0; prio--) {
        if (q->head[prio]) {
            VjTask* task = q->head[prio];
            q->head[prio] = task->next_ready;
            if (q->head[prio]) {
                q->head[prio]->prev_ready = nullptr;
            } else {
                q->tail[prio] = nullptr;
            }
            task->next_ready = nullptr;
            task->prev_ready = nullptr;
            q->count[prio]--;
            q->total_count--;
            return task;
        }
    }
    return nullptr;
}

static void ready_queue_remove(VjReadyQueue* q, VjTask* task) {
    int prio = task->priority;
    prio = std::max(prio, 0);
    if (prio >= VJ_PRIORITY_LEVELS) prio = VJ_PRIORITY_LEVELS - 1;
    
    if (task->prev_ready) {
        task->prev_ready->next_ready = task->next_ready;
    } else {
        q->head[prio] = task->next_ready;
    }
    
    if (task->next_ready) {
        task->next_ready->prev_ready = task->prev_ready;
    } else {
        q->tail[prio] = task->prev_ready;
    }
    
    task->next_ready = nullptr;
    task->prev_ready = nullptr;
    q->count[prio]--;
    q->total_count--;
}

// ============================================================================
// Scheduler Lifecycle
// ============================================================================

VjScheduler* scheduler_create_impl(VjVM* vm) {
    VjConcurrencyConfig config = concurrency_default_config_impl();
    return scheduler_create_with_config_impl(vm, &config);
}

VjScheduler* scheduler_create_with_config_impl(VjVM* vm, VjConcurrencyConfig* config) {
    VjScheduler* sched = (VjScheduler*)vj_heap_calloc(1, sizeof(VjScheduler));
    if (!sched) return nullptr;
    
    sched->config = *config;
    sched->vm = vm;
    sched->next_task_id = 1;
    sched->next_channel_id = 1;
    
    ready_queue_init(&sched->ready_queue);
    
    // Create scheduler lock
    sched->scheduler_lock = mutex_create_impl();
    if (!sched->scheduler_lock) {
        vj_heap_free(sched);
        return nullptr;
    }
    
    // Create main task
    sched->main_task = (VjTask*)vj_heap_calloc(1, sizeof(VjTask));
    if (!sched->main_task) {
        mutex_destroy_impl(sched->scheduler_lock);
        vj_heap_free(sched);
        return nullptr;
    }
    
    sched->main_task->id = sched->next_task_id++;
    sched->main_task->name = vj_heap_strdup("main");
    sched->main_task->state = VJ_TASK_RUNNING;
    sched->main_task->priority = VJ_PRIORITY_NORMAL;
    sched->main_task->scheduler = sched;
    sched->main_task->created_at_ns = get_time_ns();
    
    sched->current_task = sched->main_task;
    tls_current_task = sched->main_task;
    tls_scheduler = sched;
    
    sched->stats.tasks_created = 1;
    
    return sched;
}

void scheduler_destroy_impl(VjScheduler* sched) {
    if (!sched) return;
    
    sched->shutdown_requested = true;
    sched->running = false;
    
    // Clean up all tasks
    // In a real implementation, we'd properly terminate all tasks
    
    // Free main task
    if (sched->main_task) {
        vj_heap_free(sched->main_task->name);
        vj_heap_free(sched->main_task->context.stack_base);
        vj_heap_free(sched->main_task);
    }
    
    mutex_destroy_impl(sched->scheduler_lock);
    vj_heap_free(sched);
    
    tls_current_task = nullptr;
    tls_scheduler = nullptr;
}

bool scheduler_start_impl(VjScheduler* sched) {
    if (!sched) return false;
    sched->running = true;
    return true;
}

void scheduler_stop_impl(VjScheduler* sched) {
    if (!sched) return;
    sched->shutdown_requested = true;
    sched->running = false;
}

// ============================================================================
// Context Switching (Simplified - Cooperative)
// ============================================================================

// In a full implementation, this would save/restore CPU registers
// For now, we use a simplified cooperative model

static void switch_to_task(VjScheduler* sched, VjTask* next) {
    VjTask* current = sched->current_task;
    
    if (current == next) return;
    
    // Save current state
    if (current && current->state == VJ_TASK_RUNNING) {
        current->state = VJ_TASK_READY;
    }
    
    // Switch to next
    sched->current_task = next;
    tls_current_task = next;
    next->state = VJ_TASK_RUNNING;
    next->switch_count++;
    sched->stats.context_switches++;
}

static void schedule_next(VjScheduler* sched) {
    // Check for waking sleeping tasks
    uint64_t const now = get_time_ns();
    VjTask** pp = &sched->sleeping_tasks;
    while (*pp) {
        VjTask* task = *pp;
        if (task->wake_time_ns <= now) {
            // Wake up this task
            *pp = task->next_ready;
            task->state = VJ_TASK_READY;
            task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&sched->ready_queue, task);
        } else {
            pp = &task->next_ready;
        }
    }
    
    // Get next ready task
    VjTask* next = ready_queue_pop(&sched->ready_queue);
    if (next) {
        switch_to_task(sched, next);
    } else if (sched->current_task != sched->main_task) {
        // No tasks ready, switch to main
        switch_to_task(sched, sched->main_task);
    }
}

bool scheduler_step_impl(VjScheduler* sched) {
    if (!sched || !sched->running) return false;
    
    schedule_next(sched);
    
    // Check if any tasks remain
    return sched->ready_queue.total_count > 0 || 
           sched->sleeping_tasks != nullptr;
}

void scheduler_run_impl(VjScheduler* sched) {
    if (!sched) return;
    
    sched->running = true;
    
    while (sched->running && !sched->shutdown_requested) {
        if (!scheduler_step_impl(sched)) {
            break;  // No more tasks
        }
    }
}

// ============================================================================
// Task Management
// ============================================================================

VjTask* task_create_impl(VjScheduler* sched, VjTaskFunc* func, VjValue arg) {
    return task_create_with_stack_impl(sched, func, arg, 
                                      sched->config.default_stack_size);
}

VjTask* task_create_with_stack_impl(VjScheduler* sched, VjTaskFunc* func, 
                                   VjValue arg, size_t stack_size) {
    if (!sched) return nullptr;

    stack_size = std::max(stack_size, VJ_TASK_STACK_SIZE_MIN);
    stack_size = std::min(stack_size, VJ_TASK_STACK_SIZE_MAX);

    VjTask* task = (VjTask*)vj_heap_calloc(1, sizeof(VjTask));
    if (!task) return nullptr;
    
    // Allocate stack
    task->context.stack_base = static_cast<uint8_t*>(vj_heap_calloc(1, stack_size));
    if (!task->context.stack_base) {
        vj_heap_free(task);
        return nullptr;
    }
    task->context.stack_size = stack_size;
    task->context.stack_pointer = (char*)task->context.stack_base + stack_size;
    
    task->id = sched->next_task_id++;
    task->state = VJ_TASK_CREATED;
    task->priority = VJ_PRIORITY_NORMAL;
    task->func = func;
    task->arg = arg;
    task->scheduler = sched;
    task->vm = sched->vm;
    task->created_at_ns = get_time_ns();
    
    // Set parent
    task->parent = sched->current_task;
    if (task->parent) {
        task->next_sibling = task->parent->first_child;
        task->parent->first_child = task;
    }
    
    sched->stats.tasks_created++;
    
    return task;
}

VjTask* task_create_named_impl(VjScheduler* sched, const char* name,
                              VjTaskFunc* func, VjValue arg) {
    VjTask* task = task_create_impl(sched, func, arg);
    if (task && name) {
        task->name = vj_heap_strdup(name);
    }
    return task;
}

bool task_start_impl(VjTask* task) {
    if (!task || task->state != VJ_TASK_CREATED) return false;
    
    task->state = VJ_TASK_READY;
    ready_queue_push(&task->scheduler->ready_queue, task);
    return true;
}

void task_yield_impl(void) {
    VjScheduler* sched = tls_scheduler;
    VjTask* current = tls_current_task;
    
    if (!sched || !current) return;
    
    // Put current task back in ready queue
    if (current->state == VJ_TASK_RUNNING) {
        current->state = VJ_TASK_READY;
        ready_queue_push(&sched->ready_queue, current);
    }
    
    // Schedule next task
    schedule_next(sched);
}

void task_sleep_ms_impl(uint64_t milliseconds) {
    task_sleep_ns_impl(milliseconds * 1000000ULL);
}

void task_sleep_ns_impl(uint64_t nanoseconds) {
    VjScheduler* sched = tls_scheduler;
    VjTask* current = tls_current_task;
    
    if (!sched || !current) return;
    
    current->state = VJ_TASK_SLEEPING;
    current->block_reason = VJ_BLOCK_SLEEP;
    current->wake_time_ns = get_time_ns() + nanoseconds;
    
    // Add to sleeping list (sorted by wake time)
    VjTask** pp = &sched->sleeping_tasks;
    while (*pp && (*pp)->wake_time_ns < current->wake_time_ns) {
        pp = &(*pp)->next_ready;
    }
    current->next_ready = *pp;
    *pp = current;
    
    schedule_next(sched);
}

VjTask* task_current_impl(void) {
    return tls_current_task;
}

VjTask* task_get_impl(VjScheduler* sched, uint64_t id) {
    (void)sched;
    (void)id;
    // In full implementation, would maintain task lookup table
    return nullptr;
}

VjValue task_join_impl(VjTask* task) {
    if (!task) return vj_value_null();
    
    VjScheduler* sched = tls_scheduler;
    VjTask* current = tls_current_task;
    
    // Wait for task to complete
    while (task->state != VJ_TASK_DEAD) {
        if (current) {
            current->state = VJ_TASK_BLOCKED;
            current->block_reason = VJ_BLOCK_JOIN;
            current->block_object = task;
        }
        
        if (sched) {
            schedule_next(sched);
        } else {
            break;  // Can't wait without scheduler
        }
    }
    
    return task->result;
}

bool task_cancel_impl(VjTask* task) {
    if (!task) return false;
    if (task->state == VJ_TASK_DEAD) return false;
    
    // Mark as dead
    task->state = VJ_TASK_DEAD;
    task->scheduler->stats.tasks_failed++;
    
    return true;
}

void task_set_priority_impl(VjTask* task, VjTaskPriority priority) {
    if (!task) return;
    
    if (task->state == VJ_TASK_READY) {
        // Re-queue with new priority
        ready_queue_remove(&task->scheduler->ready_queue, task);
        task->priority = priority;
        ready_queue_push(&task->scheduler->ready_queue, task);
    } else {
        task->priority = priority;
    }
}

VjTaskState task_get_state_impl(VjTask* task) {
    return task ? task->state : VJ_TASK_DEAD;
}

VjValue task_get_result_impl(VjTask* task) {
    return task ? task->result : vj_value_null();
}

// ============================================================================
// Channel Implementation
// ============================================================================

VjChannel* channel_create_impl(VjScheduler* sched) {
    return channel_create_buffered_impl(sched, 0);
}

VjChannel* channel_create_buffered_impl(VjScheduler* sched, size_t capacity) {
    if (!sched) return nullptr;

    capacity = std::min<size_t>(capacity, VJ_CHANNEL_BUFFER_MAX);

    VjChannel* chan = (VjChannel*)vj_heap_calloc(1, sizeof(VjChannel));
    if (!chan) return nullptr;
    
    chan->id = sched->next_channel_id++;
    chan->state = VJ_CHANNEL_OPEN;
    chan->capacity = capacity;
    chan->mutex = mutex_create_impl();
    
    if (!chan->mutex) {
        vj_heap_free(chan);
        return nullptr;
    }
    
    sched->stats.channels_created++;
    
    return chan;
}

void channel_close_impl(VjChannel* chan) {
    if (!chan) return;
    
    mutex_lock_impl(chan->mutex);
    chan->state = VJ_CHANNEL_CLOSED;
    
    // Wake all waiters
    VjWaitEntry* w = chan->send_waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            w->task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        vj_heap_free(w);
        w = next;
    }
    chan->send_waiters = nullptr;
    
    w = chan->recv_waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            w->task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        vj_heap_free(w);
        w = next;
    }
    chan->recv_waiters = nullptr;
    
    mutex_unlock_impl(chan->mutex);
}

void channel_destroy_impl(VjChannel* chan) {
    if (!chan) return;
    
    channel_close_impl(chan);
    
    // Free buffer
    VjChannelEntry* e = chan->head;
    while (e) {
        VjChannelEntry* next = e->next;
        vj_heap_free(e);
        e = next;
    }
    
    mutex_destroy_impl(chan->mutex);
    vj_heap_free(chan);
}

bool channel_send_impl(VjChannel* chan, VjValue value) {
    if (!chan || chan->state == VJ_CHANNEL_CLOSED) return false;
    
    VjScheduler* sched = tls_scheduler;
    VjTask* current = tls_current_task;
    
    mutex_lock_impl(chan->mutex);
    
    // Check for waiting receivers
    if (chan->recv_waiters) {
        VjWaitEntry* w = chan->recv_waiters;
        chan->recv_waiters = w->next;
        
        if (w->value_ptr) {
            *w->value_ptr = value;
        }
        
        // Wake receiver
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            w->task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        
        vj_heap_free(w);
        chan->total_sends++;
        if (sched) sched->stats.channel_sends++;
        mutex_unlock_impl(chan->mutex);
        return true;
    }
    
    // Try to buffer
    if (chan->count < chan->capacity) {
        VjChannelEntry* e = (VjChannelEntry*)vj_heap_calloc(1, sizeof(VjChannelEntry));
        if (e) {
            e->value = value;
            e->next = nullptr;
            
            if (chan->tail) {
                chan->tail->next = e;
            } else {
                chan->head = e;
            }
            chan->tail = e;
            chan->count++;
            chan->total_sends++;
            if (sched) sched->stats.channel_sends++;
            mutex_unlock_impl(chan->mutex);
            return true;
        }
    }
    
    // Block sender
    if (!current) {
        mutex_unlock_impl(chan->mutex);
        return false;  // Can't block without current task
    }
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) {
        mutex_unlock_impl(chan->mutex);
        return false;
    }
    
    w->task = current;
    w->next = chan->send_waiters;
    chan->send_waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_CHANNEL_SEND;
    current->block_object = chan;
    
    mutex_unlock_impl(chan->mutex);
    
    // Schedule another task
    if (sched) schedule_next(sched);
    
    // When we resume, check if channel was closed
    return chan->state == VJ_CHANNEL_OPEN;
}

bool channel_try_send_impl(VjChannel* chan, VjValue value) {
    if (!chan || chan->state == VJ_CHANNEL_CLOSED) return false;
    
    mutex_lock_impl(chan->mutex);
    
    // Check for waiting receivers
    if (chan->recv_waiters) {
        VjWaitEntry* w = chan->recv_waiters;
        chan->recv_waiters = w->next;
        
        if (w->value_ptr) {
            *w->value_ptr = value;
        }
        
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        
        vj_heap_free(w);
        chan->total_sends++;
        mutex_unlock_impl(chan->mutex);
        return true;
    }
    
    // Try to buffer
    if (chan->count < chan->capacity) {
        VjChannelEntry* e = (VjChannelEntry*)vj_heap_calloc(1, sizeof(VjChannelEntry));
        if (e) {
            e->value = value;
            if (chan->tail) {
                chan->tail->next = e;
            } else {
                chan->head = e;
            }
            chan->tail = e;
            chan->count++;
            chan->total_sends++;
            mutex_unlock_impl(chan->mutex);
            return true;
        }
    }
    
    mutex_unlock_impl(chan->mutex);
    return false;  // Would block
}

bool channel_send_timeout_impl(VjChannel* chan, VjValue value, uint64_t timeout_ms) {
    (void)timeout_ms;
    // Simplified: just try send
    return channel_try_send_impl(chan, value);
}

VjValue channel_recv_impl(VjChannel* chan) {
    VjValue result = vj_value_null();
    if (!chan) return result;
    
    VjScheduler* sched = tls_scheduler;
    VjTask* current = tls_current_task;
    
    mutex_lock_impl(chan->mutex);
    
    // Check buffer first
    if (chan->head) {
        VjChannelEntry* e = chan->head;
        result = e->value;
        chan->head = e->next;
        if (!chan->head) chan->tail = nullptr;
        chan->count--;
        chan->total_recvs++;
        if (sched) sched->stats.channel_recvs++;
        
        // Wake a waiting sender if any
        if (chan->send_waiters) {
            VjWaitEntry* w = chan->send_waiters;
            chan->send_waiters = w->next;
            if (w->task) {
                w->task->state = VJ_TASK_READY;
                ready_queue_push(&w->task->scheduler->ready_queue, w->task);
            }
            vj_heap_free(w);
        }
        
        vj_heap_free(e);
        mutex_unlock_impl(chan->mutex);
        return result;
    }
    
    // Check for waiting senders
    if (chan->send_waiters) {
        VjWaitEntry* w = chan->send_waiters;
        chan->send_waiters = w->next;
        
        // Get value from sender's context (simplified)
        // In full implementation, would store value in wait entry
        
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        
        vj_heap_free(w);
        chan->total_recvs++;
        if (sched) sched->stats.channel_recvs++;
        mutex_unlock_impl(chan->mutex);
        return result;
    }
    
    // Check if closed
    if (chan->state == VJ_CHANNEL_CLOSED) {
        mutex_unlock_impl(chan->mutex);
        return result;
    }
    
    // Block receiver
    if (!current) {
        mutex_unlock_impl(chan->mutex);
        return result;
    }
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) {
        mutex_unlock_impl(chan->mutex);
        return result;
    }
    
    w->task = current;
    w->value_ptr = &result;
    w->next = chan->recv_waiters;
    chan->recv_waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_CHANNEL_RECV;
    current->block_object = chan;
    
    mutex_unlock_impl(chan->mutex);
    
    if (sched) schedule_next(sched);
    
    return result;
}

bool channel_try_recv_impl(VjChannel* chan, VjValue* out) {
    if (!chan || !out) return false;
    
    mutex_lock_impl(chan->mutex);
    
    if (chan->head) {
        VjChannelEntry* e = chan->head;
        *out = e->value;
        chan->head = e->next;
        if (!chan->head) chan->tail = nullptr;
        chan->count--;
        chan->total_recvs++;
        
        // Wake sender
        if (chan->send_waiters) {
            VjWaitEntry* w = chan->send_waiters;
            chan->send_waiters = w->next;
            if (w->task) {
                w->task->state = VJ_TASK_READY;
                ready_queue_push(&w->task->scheduler->ready_queue, w->task);
            }
            vj_heap_free(w);
        }
        
        vj_heap_free(e);
        mutex_unlock_impl(chan->mutex);
        return true;
    }
    
    mutex_unlock_impl(chan->mutex);
    return false;
}

bool channel_recv_timeout_impl(VjChannel* chan, VjValue* out, uint64_t timeout_ms) {
    (void)timeout_ms;
    return channel_try_recv_impl(chan, out);
}

bool channel_is_closed_impl(VjChannel* chan) {
    return (chan != nullptr) && chan->state == VJ_CHANNEL_CLOSED;
}

size_t channel_len_impl(VjChannel* chan) {
    return chan ? chan->count : 0;
}

size_t channel_capacity_impl(VjChannel* chan) {
    return chan ? chan->capacity : 0;
}

int channel_select_impl(VjSelectCase* cases, size_t count, uint64_t timeout_ms) {
    (void)timeout_ms;
    
    // Try each case
    for (size_t i = 0; i < count; i++) {
        if (cases[i].is_send) {
            if (channel_try_send_impl(cases[i].channel, cases[i].value)) {
                cases[i].ready = true;
                return (int)i;
            }
        } else {
            if (channel_try_recv_impl(cases[i].channel, &cases[i].value)) {
                cases[i].ready = true;
                return (int)i;
            }
        }
    }
    
    return -1;  // None ready
}

int channel_select_default_impl(VjSelectCase* cases, size_t count) {
    return channel_select_impl(cases, count, 0);
}

// ============================================================================
// Mutex Implementation
// ============================================================================

VjMutex* mutex_create_impl(void) {
    VjMutex* m = (VjMutex*)vj_heap_calloc(1, sizeof(VjMutex));
    return m;
}

VjMutex* mutex_create_recursive_impl(void) {
    VjMutex* m = mutex_create_impl();
    if (m) m->recursive = true;
    return m;
}

void mutex_destroy_impl(VjMutex* mutex) {
    if (!mutex) return;
    
    // Wake all waiters
    VjWaitEntry* w = mutex->waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        vj_heap_free(w);
        w = next;
    }
    
    vj_heap_free(mutex);
}

void mutex_lock_impl(VjMutex* mutex) {
    if (!mutex) return;
    
    VjTask* current = tls_current_task;
    VjScheduler* sched = tls_scheduler;
    
    // Check if already owned
    if (mutex->locked && mutex->owner == current) {
        if (mutex->recursive) {
            mutex->recursion++;
            return;
        }
        // Deadlock! In real implementation, would handle this
        return;
    }
    
    // Try to acquire
    if (!mutex->locked) {
        mutex->locked = true;
        mutex->owner = current;
        mutex->recursion = 1;
        if (sched) sched->stats.mutex_acquisitions++;
        return;
    }
    
    // Block
    if (!current) return;
    
    if (sched) sched->stats.mutex_contentions++;
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) return;
    
    w->task = current;
    w->next = mutex->waiters;
    mutex->waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_MUTEX;
    current->block_object = mutex;
    
    if (sched) schedule_next(sched);
}

bool mutex_try_lock_impl(VjMutex* mutex) {
    if (!mutex) return false;
    
    VjTask* current = tls_current_task;
    
    if (mutex->locked) {
        if (mutex->owner == current && mutex->recursive) {
            mutex->recursion++;
            return true;
        }
        return false;
    }
    
    mutex->locked = true;
    mutex->owner = current;
    mutex->recursion = 1;
    return true;
}

bool mutex_lock_timeout_impl(VjMutex* mutex, uint64_t timeout_ms) {
    (void)timeout_ms;
    return mutex_try_lock_impl(mutex);
}

void mutex_unlock_impl(VjMutex* mutex) {
    if (!mutex || !mutex->locked) return;

    VjTask const* current = tls_current_task;

    if (mutex->owner != current) return;  // Not owner
    
    if (mutex->recursive && mutex->recursion > 1) {
        mutex->recursion--;
        return;
    }
    
    mutex->locked = false;
    mutex->owner = nullptr;
    mutex->recursion = 0;
    
    // Wake first waiter
    if (mutex->waiters) {
        VjWaitEntry* w = mutex->waiters;
        mutex->waiters = w->next;
        
        mutex->locked = true;
        mutex->owner = w->task;
        mutex->recursion = 1;
        
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            w->task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        
        vj_heap_free(w);
    }
}

bool mutex_is_locked_impl(VjMutex* mutex) {
    return (mutex != nullptr) && mutex->locked;
}

// ============================================================================
// Semaphore Implementation
// ============================================================================

VjSemaphore* semaphore_create_impl(int32_t initial_count) {
    return semaphore_create_bounded_impl(initial_count, INT32_MAX);
}

VjSemaphore* semaphore_create_bounded_impl(int32_t initial_count, int32_t max_count) {
    VjSemaphore* sem = (VjSemaphore*)vj_heap_calloc(1, sizeof(VjSemaphore));
    if (!sem) return nullptr;
    
    sem->count = initial_count;
    sem->max_count = max_count;
    
    return sem;
}

void semaphore_destroy_impl(VjSemaphore* sem) {
    if (!sem) return;
    
    VjWaitEntry* w = sem->waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        vj_heap_free(w);
        w = next;
    }
    
    vj_heap_free(sem);
}

void semaphore_wait_impl(VjSemaphore* sem) {
    if (!sem) return;
    
    VjTask* current = tls_current_task;
    VjScheduler* sched = tls_scheduler;
    
    if (sem->count > 0) {
        sem->count--;
        return;
    }
    
    if (!current) return;
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) return;
    
    w->task = current;
    w->next = sem->waiters;
    sem->waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_SEMAPHORE;
    current->block_object = sem;
    
    if (sched) schedule_next(sched);
}

bool semaphore_try_wait_impl(VjSemaphore* sem) {
    if (!sem || sem->count <= 0) return false;
    sem->count--;
    return true;
}

bool semaphore_wait_timeout_impl(VjSemaphore* sem, uint64_t timeout_ms) {
    (void)timeout_ms;
    return semaphore_try_wait_impl(sem);
}

void semaphore_signal_impl(VjSemaphore* sem) {
    if (!sem) return;
    
    if (sem->waiters) {
        VjWaitEntry* w = sem->waiters;
        sem->waiters = w->next;
        
        if (w->task) {
            w->task->state = VJ_TASK_READY;
            w->task->block_reason = VJ_BLOCK_NONE;
            ready_queue_push(&w->task->scheduler->ready_queue, w->task);
        }
        
        vj_heap_free(w);
    } else if (sem->count < sem->max_count) {
        sem->count++;
    }
}

int32_t semaphore_get_count_impl(VjSemaphore* sem) {
    return sem ? sem->count : 0;
}

// ============================================================================
// Barrier Implementation
// ============================================================================

VjBarrier* barrier_create_impl(uint32_t count) {
    VjBarrier* b = (VjBarrier*)vj_heap_calloc(1, sizeof(VjBarrier));
    if (!b) return nullptr;
    
    b->count = count;
    
    return b;
}

void barrier_destroy_impl(VjBarrier* barrier) {
    if (!barrier) return;
    
    VjWaitEntry* w = barrier->waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        vj_heap_free(w);
        w = next;
    }
    
    vj_heap_free(barrier);
}

void barrier_wait_impl(VjBarrier* barrier) {
    if (!barrier) return;
    
    VjTask* current = tls_current_task;
    VjScheduler* sched = tls_scheduler;
    
    barrier->waiting++;
    
    if (barrier->waiting >= barrier->count) {
        // Release all waiters
        barrier->generation++;
        barrier->waiting = 0;
        
        VjWaitEntry* w = barrier->waiters;
        while (w) {
            VjWaitEntry* next = w->next;
            if (w->task) {
                w->task->state = VJ_TASK_READY;
                w->task->block_reason = VJ_BLOCK_NONE;
                ready_queue_push(&w->task->scheduler->ready_queue, w->task);
            }
            vj_heap_free(w);
            w = next;
        }
        barrier->waiters = nullptr;
        return;
    }
    
    // Block
    if (!current) return;
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) return;
    
    w->task = current;
    w->next = barrier->waiters;
    barrier->waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_BARRIER;
    current->block_object = barrier;
    
    if (sched) schedule_next(sched);
}

void barrier_reset_impl(VjBarrier* barrier, uint32_t count) {
    if (!barrier) return;
    barrier->count = count;
    barrier->waiting = 0;
    barrier->generation++;
}

// ============================================================================
// Condition Variable Implementation
// ============================================================================

VjCondVar* condvar_create_impl(void) {
    return (VjCondVar*)vj_heap_calloc(1, sizeof(VjCondVar));
}

void condvar_destroy_impl(VjCondVar* cv) {
    if (!cv) return;
    
    VjWaitEntry* w = cv->waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        vj_heap_free(w);
        w = next;
    }
    
    vj_heap_free(cv);
}

void condvar_wait_impl(VjCondVar* cv, VjMutex* mutex) {
    if (!cv || !mutex) return;
    
    VjTask* current = tls_current_task;
    VjScheduler* sched = tls_scheduler;
    
    if (!current) return;
    
    // Release mutex
    mutex_unlock_impl(mutex);
    
    // Add to wait list
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) {
        mutex_lock_impl(mutex);
        return;
    }
    
    w->task = current;
    w->next = cv->waiters;
    cv->waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_CONDVAR;
    current->block_object = cv;
    
    if (sched) schedule_next(sched);
    
    // Re-acquire mutex on wake
    mutex_lock_impl(mutex);
}

bool condvar_wait_timeout_impl(VjCondVar* cv, VjMutex* mutex, uint64_t timeout_ms) {
    (void)timeout_ms;
    condvar_wait_impl(cv, mutex);
    return true;
}

void condvar_signal_impl(VjCondVar* cv) {
    if (!cv || !cv->waiters) return;
    
    VjWaitEntry* w = cv->waiters;
    cv->waiters = w->next;
    
    if (w->task) {
        w->task->state = VJ_TASK_READY;
        w->task->block_reason = VJ_BLOCK_NONE;
        ready_queue_push(&w->task->scheduler->ready_queue, w->task);
    }
    
    vj_heap_free(w);
}

void condvar_broadcast_impl(VjCondVar* cv) {
    if (!cv) return;
    
    while (cv->waiters) {
        condvar_signal_impl(cv);
    }
}

// ============================================================================
// Wait Group Implementation
// ============================================================================

VjWaitGroup* waitgroup_create_impl(void) {
    return (VjWaitGroup*)vj_heap_calloc(1, sizeof(VjWaitGroup));
}

void waitgroup_destroy_impl(VjWaitGroup* wg) {
    if (!wg) return;
    
    VjWaitEntry* w = wg->waiters;
    while (w) {
        VjWaitEntry* next = w->next;
        vj_heap_free(w);
        w = next;
    }
    
    vj_heap_free(wg);
}

void waitgroup_add_impl(VjWaitGroup* wg, int32_t delta) {
    if (!wg) return;
    wg->count += delta;
}

void waitgroup_done_impl(VjWaitGroup* wg) {
    if (!wg) return;
    
    wg->count--;
    
    if (wg->count <= 0) {
        // Wake all waiters
        while (wg->waiters) {
            VjWaitEntry* w = wg->waiters;
            wg->waiters = w->next;
            
            if (w->task) {
                w->task->state = VJ_TASK_READY;
                w->task->block_reason = VJ_BLOCK_NONE;
                ready_queue_push(&w->task->scheduler->ready_queue, w->task);
            }
            
            vj_heap_free(w);
        }
    }
}

void waitgroup_wait_impl(VjWaitGroup* wg) {
    if (!wg) return;
    if (wg->count <= 0) return;
    
    VjTask* current = tls_current_task;
    VjScheduler* sched = tls_scheduler;
    
    if (!current) return;
    
    VjWaitEntry* w = (VjWaitEntry*)vj_heap_calloc(1, sizeof(VjWaitEntry));
    if (!w) return;
    
    w->task = current;
    w->next = wg->waiters;
    wg->waiters = w;
    
    current->state = VJ_TASK_BLOCKED;
    current->block_reason = VJ_BLOCK_JOIN;
    current->block_object = wg;
    
    if (sched) schedule_next(sched);
}

// ============================================================================
// GC Integration
// ============================================================================

void scheduler_gc_pause_impl(VjScheduler* sched) {
    if (!sched) return;
    sched->gc_pause_requested = true;
    // In full implementation, would wait for all tasks to reach safe points
}

void scheduler_gc_resume_impl(VjScheduler* sched) {
    if (!sched) return;
    sched->gc_pause_requested = false;
}

void task_gc_safepoint_impl(VjTask* task) {
    if (!task) return;
    
    VjScheduler* sched = task->scheduler;
    if (sched && sched->gc_pause_requested) {
        task->gc_suspended = true;
        sched->gc_safe_count++;
        
        // Yield to let GC run
        task_yield_impl();
        
        task->gc_suspended = false;
    }
}

void task_add_gc_root_impl(VjTask* task, void* root) {
    (void)task;
    (void)root;
    // Would add to task's GC root set
}

void task_remove_gc_root_impl(VjTask* task, void* root) {
    (void)task;
    (void)root;
    // Would remove from task's GC root set
}

void scheduler_mark_roots_impl(VjScheduler* sched) {
    (void)sched;
    // Would iterate all tasks and mark their roots
}

// ============================================================================
// Statistics and Debugging
// ============================================================================

VjConcurrencyStats* scheduler_get_stats_impl(VjScheduler* sched) {
    return sched ? &sched->stats : nullptr;
}

void scheduler_reset_stats_impl(VjScheduler* sched) {
    if (sched) {
        memset(&sched->stats, 0, sizeof(VjConcurrencyStats));
    }
}

void scheduler_print_stats_impl(VjScheduler* sched, FILE* output) {
    if (!sched || !output) return;

    VjConcurrencyStats const* s = &sched->stats;

    fprintf(output, "\n=== Concurrency Statistics ===\n\n");
    
    fprintf(output, "Tasks:\n");
    fprintf(output, "  Created:        %llu\n", (unsigned long long)s->tasks_created);
    fprintf(output, "  Completed:      %llu\n", (unsigned long long)s->tasks_completed);
    fprintf(output, "  Failed:         %llu\n", (unsigned long long)s->tasks_failed);
    fprintf(output, "  Context switches: %llu\n", (unsigned long long)s->context_switches);
    
    fprintf(output, "\nChannels:\n");
    fprintf(output, "  Created:        %llu\n", (unsigned long long)s->channels_created);
    fprintf(output, "  Sends:          %llu\n", (unsigned long long)s->channel_sends);
    fprintf(output, "  Receives:       %llu\n", (unsigned long long)s->channel_recvs);
    
    fprintf(output, "\nSynchronization:\n");
    fprintf(output, "  Mutex acquisitions: %llu\n", (unsigned long long)s->mutex_acquisitions);
    fprintf(output, "  Mutex contentions:  %llu\n", (unsigned long long)s->mutex_contentions);
    fprintf(output, "  Deadlocks detected: %llu\n", (unsigned long long)s->deadlocks_detected);
    
    if (s->work_steals > 0) {
        fprintf(output, "\nWork Stealing:\n");
        fprintf(output, "  Steals: %llu\n", (unsigned long long)s->work_steals);
    }
    
    fprintf(output, "\n");
}

int scheduler_detect_deadlocks_impl(VjScheduler* sched) {
    if (!sched) return 0;
    
    // Simple cycle detection in wait graph
    // Would implement proper cycle detection in full implementation

    int const deadlocks = 0;

    // Check for tasks waiting on each other
    // This is a simplified check
    for (int i = 0; i < VJ_PRIORITY_LEVELS; i++) {
        (void)sched->ready_queue.head[i];
    }
    
    if (deadlocks > 0) {
        sched->stats.deadlocks_detected += (uint64_t)deadlocks;
    }
    
    return deadlocks;
}

void scheduler_dump_impl(VjScheduler* sched, FILE* output) {
    if (!sched || !output) return;
    
    fprintf(output, "\n=== Scheduler State ===\n\n");
    fprintf(output, "Running: %s\n", sched->running ? "yes" : "no");
    fprintf(output, "Current task: %p (ID: %llu)\n", 
            (void*)sched->current_task,
            sched->current_task ? (unsigned long long)sched->current_task->id : 0);
    
    fprintf(output, "\nReady queues:\n");
    for (int i = VJ_PRIORITY_LEVELS - 1; i >= 0; i--) {
        fprintf(output, "  Priority %d: %zu tasks\n", i, sched->ready_queue.count[i]);
    }
    
    // Count sleeping tasks
    size_t sleeping = 0;
    VjTask const* t = sched->sleeping_tasks;
    while (t) {
        sleeping++;
        t = t->next_ready;
    }
    fprintf(output, "Sleeping tasks: %zu\n", sleeping);
    
    fprintf(output, "\n");
}

void task_dump_impl(VjTask* task, FILE* output) {
    if (!task || !output) return;
    
    fprintf(output, "Task %llu", (unsigned long long)task->id);
    if (task->name) fprintf(output, " (%s)", task->name);
    fprintf(output, ":\n");
    fprintf(output, "  State: %s\n", task_state_name_impl(task->state));
    fprintf(output, "  Priority: %d\n", task->priority);
    if (task->block_reason != VJ_BLOCK_NONE) {
        fprintf(output, "  Blocked: %s\n", block_reason_name_impl(task->block_reason));
    }
    fprintf(output, "  Switches: %llu\n", (unsigned long long)task->switch_count);
    fprintf(output, "  Total CPU: %.2f ms\n",
            static_cast<double>(task->total_run_ns) / 1e6);
}

const char* task_state_name_impl(VjTaskState state) {
    switch (state) {
        case VJ_TASK_CREATED:  return "created";
        case VJ_TASK_READY:    return "ready";
        case VJ_TASK_RUNNING:  return "running";
        case VJ_TASK_BLOCKED:  return "blocked";
        case VJ_TASK_SLEEPING: return "sleeping";
        case VJ_TASK_DEAD:     return "dead";
        default:               return "unknown";
    }
}

const char* block_reason_name_impl(VjBlockReason reason) {
    switch (reason) {
        case VJ_BLOCK_NONE:          return "none";
        case VJ_BLOCK_CHANNEL_SEND:  return "channel_send";
        case VJ_BLOCK_CHANNEL_RECV:  return "channel_recv";
        case VJ_BLOCK_MUTEX:         return "mutex";
        case VJ_BLOCK_SEMAPHORE:     return "semaphore";
        case VJ_BLOCK_BARRIER:       return "barrier";
        case VJ_BLOCK_CONDVAR:       return "condvar";
        case VJ_BLOCK_SLEEP:         return "sleep";
        case VJ_BLOCK_JOIN:          return "join";
        case VJ_BLOCK_IO:            return "io";
        default:                     return "unknown";
    }
}

} // namespace vj::runtime
