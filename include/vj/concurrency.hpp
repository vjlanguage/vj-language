/**
 * @file concurrency.h
 * @brief VJ Language Concurrency Support
 * 
 * This module provides lightweight concurrency primitives for the VJ runtime:
 * - Green threads (goroutines/fibers) - lightweight user-space threads
 * - Cooperative scheduler with work-stealing
 * - Channels for communication between tasks
 * - Synchronization primitives (mutex, semaphore, barrier)
 * - Integration with garbage collection
 * 
 * Concurrency Model:
 * - M:N threading model (M green threads on N OS threads)
 * - Cooperative scheduling at safe points (function calls, channel ops, loops)
 * - Message passing via channels (CSP-style)
 * - Optional shared memory with synchronization
 * 
 * Design Goals:
 * - Lightweight task creation (thousands of concurrent tasks)
 * - Low scheduling overhead
 * - Safe channel-based communication
 * - Deadlock detection
 * - Integration with existing VM and GC
 */

#ifndef VJ_CONCURRENCY_HPP
#define VJ_CONCURRENCY_HPP

#include "vj/vm.hpp"
#include "vj/value.hpp"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/** Default stack size for green threads (64 KB) */
#ifdef __cplusplus
inline constexpr size_t VJ_TASK_STACK_SIZE_DEFAULT = static_cast<size_t>(64) * 1024;

/** Minimum stack size (8 KB) */
inline constexpr size_t VJ_TASK_STACK_SIZE_MIN = static_cast<size_t>(8) * 1024;

/** Maximum stack size (1 MB) */
inline constexpr size_t VJ_TASK_STACK_SIZE_MAX = static_cast<size_t>(1024) * 1024;

/** Default channel buffer size */
inline constexpr size_t VJ_CHANNEL_BUFFER_DEFAULT = 0;

/** Maximum channel buffer size */
inline constexpr size_t VJ_CHANNEL_BUFFER_MAX = 4096;

/** Scheduler time slice (microseconds) */
inline constexpr uint32_t VJ_SCHEDULER_TIME_SLICE_US = 1000;

/** Maximum tasks per scheduler */
inline constexpr size_t VJ_SCHEDULER_MAX_TASKS = 65536;

/** Number of priority levels */
inline constexpr size_t VJ_PRIORITY_LEVELS = 4;
#else
#define VJ_TASK_STACK_SIZE_DEFAULT      ((size_t)64 * 1024)

/** Minimum stack size (8 KB) */
#define VJ_TASK_STACK_SIZE_MIN          ((size_t)8 * 1024)

/** Maximum stack size (1 MB) */
#define VJ_TASK_STACK_SIZE_MAX          ((size_t)1024 * 1024)

/** Default channel buffer size */
#define VJ_CHANNEL_BUFFER_DEFAULT       0  // Unbuffered by default

/** Maximum channel buffer size */
#define VJ_CHANNEL_BUFFER_MAX           4096

/** Scheduler time slice (microseconds) */
#define VJ_SCHEDULER_TIME_SLICE_US      1000

/** Maximum tasks per scheduler */
#define VJ_SCHEDULER_MAX_TASKS          65536

/** Number of priority levels */
#define VJ_PRIORITY_LEVELS              4
#endif

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjTask;
struct VjChannel;
struct VjScheduler;
struct VjMutex;
struct VjSemaphore;
struct VjBarrier;
struct VjCondVar;
struct VjWaitGroup;
struct VjConcurrencyConfig;
struct VjConcurrencyStats;

// ============================================================================
// Task (Green Thread) Types
// ============================================================================

/**
 * Task state enumeration.
 */
enum VjTaskState {
    VJ_TASK_CREATED,          // Created but not started
    VJ_TASK_READY,            // Ready to run
    VJ_TASK_RUNNING,          // Currently executing
    VJ_TASK_BLOCKED,          // Blocked on channel/sync
    VJ_TASK_SLEEPING,         // Sleeping (timed wait)
    VJ_TASK_DEAD,             // Finished execution
};

/**
 * Task priority levels.
 */
enum VjTaskPriority {
    VJ_PRIORITY_LOW = 0,
    VJ_PRIORITY_NORMAL = 1,
    VJ_PRIORITY_HIGH = 2,
    VJ_PRIORITY_CRITICAL = 3,
};

/**
 * Reason for task blocking.
 */
enum VjBlockReason {
    VJ_BLOCK_NONE = 0,
    VJ_BLOCK_CHANNEL_SEND,    // Blocked sending to channel
    VJ_BLOCK_CHANNEL_RECV,    // Blocked receiving from channel
    VJ_BLOCK_MUTEX,           // Blocked on mutex
    VJ_BLOCK_SEMAPHORE,       // Blocked on semaphore
    VJ_BLOCK_BARRIER,         // Blocked at barrier
    VJ_BLOCK_CONDVAR,         // Blocked on condition variable
    VJ_BLOCK_SLEEP,           // Sleeping
    VJ_BLOCK_JOIN,            // Waiting for another task
    VJ_BLOCK_IO,              // Blocked on I/O
};

/**
 * Task context for context switching.
 * Platform-specific implementation.
 */
struct VjTaskContext {
    void* stack_pointer;      // Current stack pointer
    void* stack_base;         // Stack base address
    size_t stack_size;        // Stack size
    void* registers[16];      // Saved registers (platform-specific)
};

/**
 * Task function signature.
 */
using VjTaskFunc = VjValue(VjTask* task, VjValue arg);

/**
 * Task structure (green thread).
 */
struct VjTask {
    uint64_t id;              // Unique task ID
    char* name;               // Task name (optional)
    VjTaskState state;        // Current state
    VjTaskPriority priority;  // Scheduling priority
    
    // Execution
    VjTaskFunc* func;         // Entry function
    VjValue arg;              // Argument to function
    VjValue result;           // Result value
    
    // Context
    VjTaskContext context;    // CPU context for switching
    VjVM* vm;                 // Associated VM (or NULL for shared)
    
    // Blocking
    VjBlockReason block_reason;
    void* block_object;       // Channel/mutex blocking on
    uint64_t wake_time_ns;    // Time to wake (for sleep)
    
    // Hierarchy
    VjTask* parent;           // Parent task (spawner)
    VjTask* first_child;      // First child task
    VjTask* next_sibling;     // Next sibling task
    
    // Scheduler
    VjScheduler* scheduler;   // Owning scheduler
    VjTask* next_ready;       // Next in ready queue
    VjTask* prev_ready;       // Previous in ready queue
    
    // Statistics
    uint64_t created_at_ns;   // Creation timestamp
    uint64_t total_run_ns;    // Total CPU time
    uint64_t switch_count;    // Context switch count
    
    // GC support
    bool gc_suspended;        // Suspended for GC
    void* gc_roots;           // Task-local GC roots
};

// ============================================================================
// Channel Types
// ============================================================================

/**
 * Channel state.
 */
enum VjChannelState {
    VJ_CHANNEL_OPEN,          // Normal operation
    VJ_CHANNEL_CLOSED,        // Closed, no more sends
};

/**
 * Channel buffer entry.
 */
struct VjChannelEntry {
    VjValue value;
    struct VjChannelEntry* next;
};

/**
 * Wait queue entry.
 */
struct VjWaitEntry {
    VjTask* task;
    VjValue* value_ptr;       // For recv: where to store value
    struct VjWaitEntry* next;
};

/**
 * Channel for inter-task communication.
 */
struct VjChannel {
    uint64_t id;              // Channel ID
    VjChannelState state;     // Open or closed
    
    // Buffer
    size_t capacity;          // Buffer capacity (0 = unbuffered)
    size_t count;             // Current items in buffer
    VjChannelEntry* head;     // Buffer head
    VjChannelEntry* tail;     // Buffer tail
    
    // Wait queues
    VjWaitEntry* send_waiters;    // Tasks waiting to send
    VjWaitEntry* recv_waiters;    // Tasks waiting to receive
    
    // Synchronization
    VjMutex* mutex;           // Internal lock
    
    // Statistics
    uint64_t total_sends;     // Total successful sends
    uint64_t total_recvs;     // Total successful receives
};

/**
 * Select case for multi-channel operations.
 */
struct VjSelectCase {
    VjChannel* channel;       // Channel to operate on
    bool is_send;             // true = send, false = receive
    VjValue value;            // Value to send / received value
    bool ready;               // Case is ready
};

// ============================================================================
// Synchronization Primitives
// ============================================================================

/**
 * Mutex (mutual exclusion lock).
 */
struct VjMutex {
    bool locked;              // Currently locked
    VjTask* owner;            // Owning task
    VjWaitEntry* waiters;     // Waiting tasks
    uint32_t recursion;       // Recursion count (if recursive)
    bool recursive;           // Allow recursive locking
};

/**
 * Semaphore.
 */
struct VjSemaphore {
    int32_t count;            // Current count
    int32_t max_count;        // Maximum count
    VjWaitEntry* waiters;     // Waiting tasks
};

/**
 * Barrier for synchronizing multiple tasks.
 */
struct VjBarrier {
    uint32_t count;           // Number of tasks to wait for
    uint32_t waiting;         // Currently waiting
    uint32_t generation;      // Barrier generation
    VjWaitEntry* waiters;     // Waiting tasks
};

/**
 * Condition variable.
 */
struct VjCondVar {
    VjWaitEntry* waiters;     // Waiting tasks
    VjMutex* mutex;           // Associated mutex
};

/**
 * Wait group for waiting on multiple tasks.
 */
struct VjWaitGroup {
    int32_t count;            // Tasks in group
    VjWaitEntry* waiters;     // Tasks waiting on group
};

// ============================================================================
// Scheduler Types
// ============================================================================

/**
 * Scheduler configuration.
 */
struct VjConcurrencyConfig {
    size_t num_workers;       // Number of OS worker threads
    size_t default_stack_size; // Default task stack size
    uint32_t time_slice_us;   // Time slice in microseconds
    bool preemptive;          // Enable preemptive scheduling
    bool work_stealing;       // Enable work stealing
    bool deadlock_detection;  // Enable deadlock detection
    size_t max_tasks;         // Maximum concurrent tasks
};

/**
 * Scheduler statistics.
 */
struct VjConcurrencyStats {
    uint64_t tasks_created;   // Total tasks created
    uint64_t tasks_completed; // Tasks completed
    uint64_t tasks_failed;    // Tasks failed with error
    uint64_t context_switches; // Total context switches
    uint64_t channels_created; // Channels created
    uint64_t channel_sends;   // Successful channel sends
    uint64_t channel_recvs;   // Successful channel receives
    uint64_t mutex_acquisitions;
    uint64_t mutex_contentions;
    uint64_t deadlocks_detected;
    uint64_t work_steals;     // Work stealing events
    uint64_t total_blocked_ns; // Total time tasks spent blocked
};

/**
 * Ready queue (priority-based).
 */
struct VjReadyQueue {
    VjTask* head[VJ_PRIORITY_LEVELS];
    VjTask* tail[VJ_PRIORITY_LEVELS];
    size_t count[VJ_PRIORITY_LEVELS];
    size_t total_count;
};

/**
 * Scheduler for managing green threads.
 */
struct VjScheduler {
    VjConcurrencyConfig config;
    
    // Task management
    VjTask* current_task;     // Currently running task
    VjTask* main_task;        // Main task
    VjReadyQueue ready_queue; // Ready tasks by priority
    VjTask* sleeping_tasks;   // Tasks sleeping (sorted by wake time)
    
    // ID generation
    uint64_t next_task_id;
    uint64_t next_channel_id;
    
    // Worker threads (for M:N model)
    void* workers;            // Platform-specific worker array
    size_t num_workers;
    
    // Synchronization
    VjMutex* scheduler_lock;  // Scheduler lock
    bool running;             // Scheduler running
    bool shutdown_requested;  // Shutdown in progress
    
    // GC integration
    VjVM* vm;                 // Associated VM
    bool gc_pause_requested;  // GC wants to pause all tasks
    uint32_t gc_safe_count;   // Tasks at safe points
    
    // Statistics
    VjConcurrencyStats stats;
};

// ============================================================================
// Scheduler Lifecycle
// ============================================================================

/**
 * Get default concurrency configuration.
 */
VjConcurrencyConfig vj_concurrency_default_config(void);

/**
 * Create a new scheduler.
 */
VjScheduler* vj_scheduler_create(VjVM* vm);

/**
 * Create scheduler with custom configuration.
 */
VjScheduler* vj_scheduler_create_with_config(VjVM* vm, VjConcurrencyConfig* config);

/**
 * Destroy scheduler and all tasks.
 */
void vj_scheduler_destroy(VjScheduler* sched);

/**
 * Start the scheduler.
 */
bool vj_scheduler_start(VjScheduler* sched);

/**
 * Stop the scheduler (graceful shutdown).
 */
void vj_scheduler_stop(VjScheduler* sched);

/**
 * Run scheduler until all tasks complete.
 */
void vj_scheduler_run(VjScheduler* sched);

/**
 * Run one scheduling cycle.
 */
bool vj_scheduler_step(VjScheduler* sched);

// ============================================================================
// Task Management
// ============================================================================

/**
 * Create a new task.
 */
VjTask* vj_task_create(VjScheduler* sched, VjTaskFunc* func, VjValue arg);

/**
 * Create task with custom stack size.
 */
VjTask* vj_task_create_with_stack(VjScheduler* sched, VjTaskFunc* func, 
                                   VjValue arg, size_t stack_size);

/**
 * Create named task.
 */
VjTask* vj_task_create_named(VjScheduler* sched, const char* name,
                              VjTaskFunc* func, VjValue arg);

/**
 * Start a created task.
 */
bool vj_task_start(VjTask* task);

/**
 * Yield execution to other tasks.
 */
void vj_task_yield(void);

/**
 * Sleep for specified duration.
 */
void vj_task_sleep_ms(uint64_t milliseconds);

/**
 * Sleep for nanoseconds.
 */
void vj_task_sleep_ns(uint64_t nanoseconds);

/**
 * Get current running task.
 */
VjTask* vj_task_current(void);

/**
 * Get task by ID.
 */
VjTask* vj_task_get(VjScheduler* sched, uint64_t id);

/**
 * Wait for task to complete.
 */
VjValue vj_task_join(VjTask* task);

/**
 * Cancel a task.
 */
bool vj_task_cancel(VjTask* task);

/**
 * Set task priority.
 */
void vj_task_set_priority(VjTask* task, VjTaskPriority priority);

/**
 * Get task state.
 */
VjTaskState vj_task_get_state(VjTask* task);

/**
 * Get task result (after join).
 */
VjValue vj_task_get_result(VjTask* task);

// ============================================================================
// Channel Operations
// ============================================================================

/**
 * Create an unbuffered channel.
 */
VjChannel* vj_channel_create(VjScheduler* sched);

/**
 * Create a buffered channel.
 */
VjChannel* vj_channel_create_buffered(VjScheduler* sched, size_t capacity);

/**
 * Close a channel.
 */
void vj_channel_close(VjChannel* chan);

/**
 * Destroy a channel.
 */
void vj_channel_destroy(VjChannel* chan);

/**
 * Send value on channel (blocking).
 */
bool vj_channel_send(VjChannel* chan, VjValue value);

/**
 * Try to send without blocking.
 */
bool vj_channel_try_send(VjChannel* chan, VjValue value);

/**
 * Send with timeout.
 */
bool vj_channel_send_timeout(VjChannel* chan, VjValue value, uint64_t timeout_ms);

/**
 * Receive value from channel (blocking).
 */
VjValue vj_channel_recv(VjChannel* chan);

/**
 * Try to receive without blocking.
 */
bool vj_channel_try_recv(VjChannel* chan, VjValue* out);

/**
 * Receive with timeout.
 */
bool vj_channel_recv_timeout(VjChannel* chan, VjValue* out, uint64_t timeout_ms);

/**
 * Check if channel is closed.
 */
bool vj_channel_is_closed(VjChannel* chan);

/**
 * Get number of items in channel buffer.
 */
size_t vj_channel_len(VjChannel* chan);

/**
 * Get channel capacity.
 */
size_t vj_channel_capacity(VjChannel* chan);

/**
 * Select from multiple channels.
 * Returns index of ready case, or -1 on timeout.
 */
int vj_channel_select(VjSelectCase* cases, size_t count, uint64_t timeout_ms);

/**
 * Select with default case (non-blocking).
 */
int vj_channel_select_default(VjSelectCase* cases, size_t count);

// ============================================================================
// Mutex Operations
// ============================================================================

/**
 * Create a mutex.
 */
VjMutex* vj_mutex_create(void);

/**
 * Create a recursive mutex.
 */
VjMutex* vj_mutex_create_recursive(void);

/**
 * Destroy a mutex.
 */
void vj_mutex_destroy(VjMutex* mutex);

/**
 * Lock mutex (blocking).
 */
void vj_mutex_lock(VjMutex* mutex);

/**
 * Try to lock mutex without blocking.
 */
bool vj_mutex_try_lock(VjMutex* mutex);

/**
 * Lock with timeout.
 */
bool vj_mutex_lock_timeout(VjMutex* mutex, uint64_t timeout_ms);

/**
 * Unlock mutex.
 */
void vj_mutex_unlock(VjMutex* mutex);

/**
 * Check if mutex is locked.
 */
bool vj_mutex_is_locked(VjMutex* mutex);

// ============================================================================
// Semaphore Operations
// ============================================================================

/**
 * Create a semaphore.
 */
VjSemaphore* vj_semaphore_create(int32_t initial_count);

/**
 * Create bounded semaphore.
 */
VjSemaphore* vj_semaphore_create_bounded(int32_t initial_count, int32_t max_count);

/**
 * Destroy semaphore.
 */
void vj_semaphore_destroy(VjSemaphore* sem);

/**
 * Wait (decrement) on semaphore.
 */
void vj_semaphore_wait(VjSemaphore* sem);

/**
 * Try wait without blocking.
 */
bool vj_semaphore_try_wait(VjSemaphore* sem);

/**
 * Wait with timeout.
 */
bool vj_semaphore_wait_timeout(VjSemaphore* sem, uint64_t timeout_ms);

/**
 * Signal (increment) semaphore.
 */
void vj_semaphore_signal(VjSemaphore* sem);

/**
 * Get current count.
 */
int32_t vj_semaphore_get_count(VjSemaphore* sem);

// ============================================================================
// Barrier Operations
// ============================================================================

/**
 * Create a barrier.
 */
VjBarrier* vj_barrier_create(uint32_t count);

/**
 * Destroy barrier.
 */
void vj_barrier_destroy(VjBarrier* barrier);

/**
 * Wait at barrier.
 */
void vj_barrier_wait(VjBarrier* barrier);

/**
 * Reset barrier for reuse.
 */
void vj_barrier_reset(VjBarrier* barrier, uint32_t count);

// ============================================================================
// Condition Variable Operations
// ============================================================================

/**
 * Create a condition variable.
 */
VjCondVar* vj_condvar_create(void);

/**
 * Destroy condition variable.
 */
void vj_condvar_destroy(VjCondVar* cv);

/**
 * Wait on condition variable.
 */
void vj_condvar_wait(VjCondVar* cv, VjMutex* mutex);

/**
 * Wait with timeout.
 */
bool vj_condvar_wait_timeout(VjCondVar* cv, VjMutex* mutex, uint64_t timeout_ms);

/**
 * Signal one waiting task.
 */
void vj_condvar_signal(VjCondVar* cv);

/**
 * Signal all waiting tasks.
 */
void vj_condvar_broadcast(VjCondVar* cv);

// ============================================================================
// Wait Group Operations
// ============================================================================

/**
 * Create a wait group.
 */
VjWaitGroup* vj_waitgroup_create(void);

/**
 * Destroy wait group.
 */
void vj_waitgroup_destroy(VjWaitGroup* wg);

/**
 * Add to wait group count.
 */
void vj_waitgroup_add(VjWaitGroup* wg, int32_t delta);

/**
 * Mark one task as done.
 */
void vj_waitgroup_done(VjWaitGroup* wg);

/**
 * Wait for all tasks to complete.
 */
void vj_waitgroup_wait(VjWaitGroup* wg);

// ============================================================================
// GC Integration
// ============================================================================

/**
 * Request all tasks to reach safe points for GC.
 */
void vj_scheduler_gc_pause(VjScheduler* sched);

/**
 * Resume all tasks after GC.
 */
void vj_scheduler_gc_resume(VjScheduler* sched);

/**
 * Mark task for GC to process.
 * Called at safe points.
 */
void vj_task_gc_safepoint(VjTask* task);

/**
 * Add GC root for task.
 */
void vj_task_add_gc_root(VjTask* task, void* root);

/**
 * Remove GC root from task.
 */
void vj_task_remove_gc_root(VjTask* task, void* root);

/**
 * Mark all task roots (called by GC).
 */
void vj_scheduler_mark_roots(VjScheduler* sched);

// ============================================================================
// Statistics and Debugging
// ============================================================================

/**
 * Get scheduler statistics.
 */
VjConcurrencyStats* vj_scheduler_get_stats(VjScheduler* sched);

/**
 * Reset statistics.
 */
void vj_scheduler_reset_stats(VjScheduler* sched);

/**
 * Print statistics.
 */
void vj_scheduler_print_stats(VjScheduler* sched, FILE* output);

/**
 * Detect deadlocks.
 * Returns number of deadlocked tasks.
 */
int vj_scheduler_detect_deadlocks(VjScheduler* sched);

/**
 * Dump scheduler state for debugging.
 */
void vj_scheduler_dump(VjScheduler* sched, FILE* output);

/**
 * Dump task state for debugging.
 */
void vj_task_dump(VjTask* task, FILE* output);

/**
 * Get task state name.
 */
const char* vj_task_state_name(VjTaskState state);

/**
 * Get block reason name.
 */
const char* vj_block_reason_name(VjBlockReason reason);

#endif /* VJ_CONCURRENCY_H */
