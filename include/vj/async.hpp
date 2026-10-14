/**
 * @file async.h
 * @brief Async/await runtime support for VJ Language
 * 
 * Provides infrastructure for asynchronous programming including:
 * - Futures and Promises
 * - Async executors
 * - Cooperative multitasking
 * - Async I/O integration
 */

#ifndef VJ_ASYNC_HPP
#define VJ_ASYNC_HPP

#include "vj/atomics.hpp"
#include "vj/lockfree.hpp"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjFuture;
struct VjPromise;
struct VjAsyncExecutor;
struct VjAsyncTask;
struct VjAsyncContext;

/** Owner-loop timer state for an explicit cancellation source. */
struct VjCancellationTokenTimerContext {
    VjFuture* future;
    uint64_t timeout_handle;
    bool fired;
};

// ============================================================================
// Types and Enums
// ============================================================================

/**
 * Future state
 */
enum VjFutureState {
    VJ_FUTURE_PENDING,      // Not yet resolved
    VJ_FUTURE_RUNNING,      // Claimed by an executor; cancellation is no longer admissible
    VJ_FUTURE_RESOLVED,     // Successfully completed with value
    VJ_FUTURE_REJECTED,     // Completed with error
    VJ_FUTURE_CANCELLED     // Cancelled before completion
};

/**
 * Result of a bounded future wait.
 *
 * A timeout is an observation of the wait operation. It does not mutate the
 * future state or cancel the underlying work.
 */
enum VjFutureWaitResult {
    VJ_FUTURE_WAIT_RESOLVED,
    VJ_FUTURE_WAIT_REJECTED,
    VJ_FUTURE_WAIT_CANCELLED,
    VJ_FUTURE_WAIT_TIMED_OUT,
    VJ_FUTURE_WAIT_INVALID
};

/**
 * Async task state
 */
enum VjAsyncTaskState {
    VJ_ASYNC_TASK_CREATED,      // Just created
    VJ_ASYNC_TASK_QUEUED,       // Waiting in executor queue
    VJ_ASYNC_TASK_RUNNING,      // Currently executing
    VJ_ASYNC_TASK_SUSPENDED,    // Awaiting something
    VJ_ASYNC_TASK_COMPLETED,    // Finished
    VJ_ASYNC_TASK_FAILED        // Failed with error
};

/**
 * Async executor type
 */
enum VjExecutorType {
    VJ_EXECUTOR_SINGLE_THREADED,    // Single-threaded event loop
    VJ_EXECUTOR_THREAD_POOL,        // Thread pool based
    VJ_EXECUTOR_WORK_STEALING       // Work-stealing scheduler
};

/**
 * Callback types
 */
using VjAsyncCallback = void(void* result, void* error, void* user_data);
using VjAsyncTaskFn = void(VjAsyncContext* ctx, void* arg);
using VjPollFn = bool(void* user_data);  // Returns true when ready

/**
 * Ownership hooks for VJ values crossing an async boundary.
 *
 * The async runtime treats the payload as opaque bits. The owner of the
 * runtime value must classify those bits and retain/release only values that
 * actually need ownership; scalar values must remain no-ops.
 */
using VjAsyncValueRetainFn = void(uint64_t value_bits, void* user_data);
using VjAsyncValueReleaseFn = void(uint64_t value_bits, void* user_data);
using VjAsyncErrorRetainFn = void(void* error, void* user_data);
using VjAsyncErrorReleaseFn = void(void* error, void* user_data);
using VjAsyncPayloadRetainFn = void(uint64_t value_bits, void* user_data);
using VjAsyncPayloadDestroyFn = void(uint64_t value_bits, void* user_data);
using VjAsyncFutureOwnerReleaseFn = void(void* user_data);

struct VjAsyncOwnership {
    VjAsyncValueRetainFn* retain_value;
    VjAsyncValueReleaseFn* release_value;
    VjAsyncErrorRetainFn* retain_error;
    VjAsyncErrorReleaseFn* release_error;
    void* user_data;
};

using VjAsyncTaskArgRetainFn = void(void* arg, void* user_data);
using VjAsyncTaskArgReleaseFn = void(void* arg, void* user_data);

struct VjAsyncTaskArgOwnership {
    VjAsyncTaskArgRetainFn* retain;
    VjAsyncTaskArgReleaseFn* release;
    void* user_data;
};

/** Configure ownership hooks before creating futures/tasks. */
void vj_async_set_ownership(VjAsyncOwnership ownership);
/** Disable ownership hooks for subsequently created futures/tasks. */
void vj_async_clear_ownership(void);

// ============================================================================
// Future - Represents an async value
// ============================================================================

/**
 * Future result storage
 */
struct VjFutureResult {
    uint64_t value;             // Result value (or pointer)
    void* error;                // Error if rejected
};

/**
 * Waiter in the waitlist
 */
struct VjFutureWaiter {
    struct VjFutureWaiter* next;
    VjAsyncCallback* callback;
    void* user_data;
    VjAsyncTask* task;          // Task to resume (if await)
    bool holds_future;          // Callback waiter owns one future reference
};

using VjFutureSubscription = VjFutureWaiter*;

/**
 * Future - a value that may not yet be available
 */
struct VjFuture {
    VjAtomicInt32 state;        // VjFutureState
    VjAtomicInt32 ref_count;    // Reference counting
    VjFutureResult result;      // The result when resolved
    VjSpinlock lock;            // For waiter list
    VjFutureWaiter* waiters;    // List of waiting callbacks
    VjPromise* promise;         // Associated promise (if any)
    VjAsyncOwnership ownership; // Payload owner captured at creation
    bool owns_value;            // Resolved payload has a retained owner
    bool owns_error;            // Rejected payload has a retained owner
    VjAsyncPayloadRetainFn* retain_value_payload; // Internal composite payload retain hook
    VjAsyncPayloadDestroyFn* destroy_value; // Internal payload destructor
    void* destroy_value_user_data;
    // Called exactly once when the final future reference is released,
    // including pending and cancelled futures.
    VjAsyncFutureOwnerReleaseFn* release_owner;
    void* owner_user_data;
};

/**
 * Create a new pending future
 */
VjFuture* vj_future_create(void);

/**
 * Increment reference count
 */
void vj_future_retain(VjFuture* future);

/**
 * Decrement reference count (frees if zero)
 */
void vj_future_release(VjFuture* future);

/**
 * Get future state
 */
VjFutureState vj_future_state(const VjFuture* future);

/**
 * Check if future is complete (resolved, rejected, or cancelled)
 */
bool vj_future_is_complete(const VjFuture* future);

/**
 * Get result (blocks if not complete)
 * @return true if resolved with value, false if rejected/cancelled
 */
bool vj_future_get(VjFuture* future, uint64_t* out_value, void** out_error);

/**
 * Wait for a future for at most timeout_ms milliseconds.
 *
 * A zero timeout performs a non-blocking poll. VJ_FUTURE_WAIT_TIMED_OUT does
 * not change the future state; the caller may wait again, cancel when allowed,
 * or release the future according to its ownership contract.
 */
VjFutureWaitResult vj_future_wait_for(VjFuture* future, uint64_t timeout_ms,
                                      uint64_t* out_value, void** out_error);

/**
 * Poll future (non-blocking)
 * @return true if complete
 */
bool vj_future_poll(VjFuture* future);

/**
 * Add callback for when future completes
 */
void vj_future_on_complete(VjFuture* future, VjAsyncCallback* callback, void* user_data);

/** Subscribe and return a token that can remove a pending callback. */
VjFutureSubscription vj_future_subscribe(VjFuture* future,
                                         VjAsyncCallback* callback, void* user_data);
/** Remove a pending subscription; returns false if it already completed/was removed. */
bool vj_future_unsubscribe(VjFuture* future, VjFutureSubscription subscription);

/**
 * Cancel the future
 */
bool vj_future_cancel(VjFuture* future);

/**
 * Claim a pending future for execution.
 *
 * Only one executor can claim a future. Once claimed, cancellation fails and
 * the executor must resolve or reject the associated promise.
 */
bool vj_future_try_start(VjFuture* future);

// ============================================================================
// Promise - Used to resolve a future
// ============================================================================

/**
 * Promise - the write side of a future
 */
struct VjPromise {
    VjFuture* future;
    VjAtomicBool completed;     // Already resolved/rejected?
};

/**
 * Create a promise (also creates associated future)
 */
VjPromise* vj_promise_create(void);

/**
 * Get the future associated with this promise
 */
VjFuture* vj_promise_get_future(VjPromise* promise);

/**
 * Resolve the promise with a value
 * @return true if successful, false if already completed
 */
bool vj_promise_resolve(VjPromise* promise, uint64_t value);

/**
 * Reject the promise with an error
 * @return true if successful, false if already completed
 */
bool vj_promise_reject(VjPromise* promise, void* error);

/**
 * Destroy the promise (releases future reference)
 */
void vj_promise_destroy(VjPromise* promise);

// ============================================================================
// Async Task - A suspendable computation
// ============================================================================

/**
 * Saved execution state for resumption
 */
struct VjAsyncFrame {
    void* frame_ptr;            // Stack frame pointer
    void* instruction_ptr;      // Resume point
    uint64_t registers[16];     // Saved registers
};

/**
 * Async task - represents a suspendable async function
 */
struct VjAsyncTask {
    VjAsyncTaskState state;
    VjAsyncTaskFn* func;
    void* arg;
    VjFuture* result_future;    // Future for task result
    VjFuture* awaiting;         // Future being awaited
    VjAsyncFrame frame;         // Saved state for resumption
    VjAsyncExecutor* executor;  // Owning executor
    void* user_data;
    VjAsyncTaskArgOwnership arg_ownership;
    uint64_t id;
    struct VjAsyncTask* next;   // For queuing
};

/**
 * Create an async task
 */
VjAsyncTask* vj_async_task_create(VjAsyncTaskFn* func, void* arg);
VjAsyncTask* vj_async_task_create_owned(VjAsyncTaskFn* func, void* arg,
                                        VjAsyncTaskArgOwnership ownership);

/**
 * Get task state
 */
VjAsyncTaskState vj_async_task_state(const VjAsyncTask* task);

/**
 * Get task result future
 */
VjFuture* vj_async_task_future(VjAsyncTask* task);

/**
 * Destroy task (after completion)
 */
void vj_async_task_destroy(VjAsyncTask* task);

// ============================================================================
// Async Context - Passed to async functions
// ============================================================================

/**
 * Context available to async functions
 */
struct VjAsyncContext {
    VjAsyncTask* task;          // Current task
    VjAsyncExecutor* executor;  // Current executor
};

/**
 * Await a future (suspends current task and returns to the executor).
 * @return true if future was resolved with value; false if the task was
 *         suspended (caller must return from the task function; the executor
 *         re-invokes it when the future completes)
 */
bool vj_async_await(VjAsyncContext* ctx, VjFuture* future, uint64_t* out_value);

/**
 * Yield control back to executor
 */
void vj_async_yield(VjAsyncContext* ctx);

/**
 * Return a value from async function
 */
void vj_async_return(VjAsyncContext* ctx, uint64_t value);

/**
 * Throw an error from async function
 */
void vj_async_throw(VjAsyncContext* ctx, void* error);

// ============================================================================
// Async Executor - Runs async tasks
// ============================================================================

/**
 * Executor configuration
 */
struct VjExecutorConfig {
    VjExecutorType type;
    size_t num_threads;         // For thread pool/work-stealing
    size_t task_queue_size;     // Maximum queued tasks
    bool enable_steal;          // Enable work stealing
};

/**
 * Default executor configuration
 */
VjExecutorConfig vj_executor_default_config(void);

/**
 * Async executor
 */
struct VjAsyncExecutor {
    VjExecutorConfig config;
    VjAtomicBool running;
    VjAtomicBool shutdown;
    VjSpinlock lifecycle_lock;    // Serializes shutdown with task admission
    VjMPMCQueue task_queue;     // Pending tasks
    VjAtomicSize task_count;
    VjAtomicUint64 next_task_id;
    
    // Thread pool (if applicable)
    void* threads;              // Worker threads
    size_t num_threads;
    
    // Work-stealing deques (if applicable)
    VjWorkStealingDeque* work_queues;
    
    // Statistics
    VjAtomicUint64 tasks_completed;
    VjAtomicUint64 tasks_failed;
};

/**
 * Create an executor
 */
VjAsyncExecutor* vj_executor_create(VjExecutorConfig config);

/**
 * Destroy executor.
 *
 * Shutdown is requested first. Queued tasks are cancelled and running tasks
 * are allowed to finish; destruction waits for an active vj_executor_run()
 * call to return before releasing executor storage. Do not destroy an
 * executor from one of its own task callbacks.
 */
void vj_executor_destroy(VjAsyncExecutor* executor);

/**
 * Spawn an async task
 * @return Future for the task result
 */
VjFuture* vj_executor_spawn(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg);
VjFuture* vj_executor_spawn_owned(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg,
                                  VjAsyncTaskArgOwnership ownership);

/**
 * Submit a simple callback task
 */
bool vj_executor_submit(VjAsyncExecutor* executor, void (*func)(void*), void* arg);

/**
 * Run executor (blocks until shutdown or no tasks).
 *
 * Only one run call may be active for an executor. A concurrent second call
 * returns without taking ownership of the worker loop.
 */
void vj_executor_run(VjAsyncExecutor* executor);

/**
 * Run one tick of the executor (non-blocking)
 * @return true if work was done
 */
bool vj_executor_tick(VjAsyncExecutor* executor);

/**
 * Shutdown executor
 */
void vj_executor_shutdown(VjAsyncExecutor* executor);

/**
 * Check if executor is running
 */
bool vj_executor_is_running(const VjAsyncExecutor* executor);

/**
 * Get number of pending tasks
 */
size_t vj_executor_pending_count(const VjAsyncExecutor* executor);

// ============================================================================
// Global Executor
// ============================================================================

/**
 * Get the global default executor
 */
VjAsyncExecutor* vj_executor_global(void);

/**
 * Initialize global executor
 */
void vj_executor_global_init(VjExecutorConfig config);

/**
 * Shutdown global executor
 */
void vj_executor_global_shutdown(void);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Create an immediately resolved future
 */
VjFuture* vj_future_resolved(uint64_t value);

/**
 * Create an immediately rejected future
 */
VjFuture* vj_future_rejected(void* error);

/**
 * Wait for all futures to complete
 * @return Future that resolves when all complete
 */
VjFuture* vj_future_all(VjFuture** futures, size_t count);

/**
 * Wait for first future to complete
 * @return Future that resolves with first result
 */
VjFuture* vj_future_race(VjFuture** futures, size_t count);

/**
 * Create a future that resolves after delay (ms)
 */
VjFuture* vj_future_delay(uint64_t milliseconds, VjAsyncExecutor* executor);

/**
 * Chain futures: when first completes, run mapper
 */
using VjFutureMapper = VjFuture*(uint64_t value, void* user_data);
VjFuture* vj_future_then(VjFuture* future, VjFutureMapper* mapper, void* user_data);

/**
 * Handle errors in future
 */
using VjFutureErrorHandler = VjFuture*(void* error, void* user_data);
VjFuture* vj_future_catch(VjFuture* future, VjFutureErrorHandler* handler, void* user_data);

// ============================================================================
// Async I/O Integration (Stub)
// ============================================================================

/**
 * Poll for I/O readiness
 */
struct VjPollResult {
    int fd;
    bool read_ready;
    bool write_ready;
    bool error;
};

/**
 * Register file descriptor for async I/O
 */
VjFuture* vj_async_read_ready(VjAsyncExecutor* executor, int fd);
VjFuture* vj_async_write_ready(VjAsyncExecutor* executor, int fd);

#endif /* VJ_ASYNC_H */
