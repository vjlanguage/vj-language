/**
 * @file lazy_init.h
 * @brief Lazy Initialization Utilities for VJ Runtime
 * 
 * Provides thread-safe lazy initialization patterns, deferred
 * computation, and on-demand resource allocation.
 */

#ifndef VJ_LAZY_INIT_HPP
#define VJ_LAZY_INIT_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <atomic>
using atomic_int = std::atomic<int>;

// ============================================================================
// Lazy Value States
// ============================================================================

/** Lazy value state; the underlying integer is the atomic storage contract. */
enum class VjLazyState : int {
    Uninit = 0,              /**< Not initialized */
    Initializing,            /**< Currently being initialized */
    Ready,                   /**< Fully initialized */
    Error,                   /**< Initialization failed */
};

// Stable integer projections for the existing atomic/C++ call sites.
inline constexpr int VJ_LAZY_UNINIT = static_cast<int>(VjLazyState::Uninit);
inline constexpr int VJ_LAZY_INITIALIZING = static_cast<int>(VjLazyState::Initializing);
inline constexpr int VJ_LAZY_READY = static_cast<int>(VjLazyState::Ready);
inline constexpr int VJ_LAZY_ERROR = static_cast<int>(VjLazyState::Error);

static_assert(sizeof(VjLazyState) == sizeof(int));
static_assert(static_cast<int>(VjLazyState::Ready) == 2);

// ============================================================================
// Once Cell
// ============================================================================

/** Thread-safe single-initialization cell */
struct VjOnceCell {
    atomic_int state;           /**< Initialization state */
    void* value;                /**< Stored value */
    const char* error;          /**< Error message if failed */
};

/** Initializer function type */
using VjInitFn = void*(void* ctx);

/** Static initializer for VjOnceCell */
#define VJ_ONCE_CELL_INIT { 0, nullptr, nullptr }

/**
 * Get value from once cell, initializing if needed.
 * Thread-safe: only one thread will call init_fn.
 * @param cell Once cell
 * @param init_fn Initialization function
 * @param ctx Context passed to init_fn
 * @return Value or NULL on failure
 */
void* vj_once_get(VjOnceCell* cell, VjInitFn* init_fn, void* ctx);

/**
 * Get value from once cell if initialized.
 * @param cell Once cell
 * @return Value or NULL if not yet initialized
 */
void* vj_once_get_if_ready(const VjOnceCell* cell);

/**
 * Check if once cell is initialized.
 * @param cell Once cell
 * @return true if initialized
 */
bool vj_once_is_ready(const VjOnceCell* cell);

/**
 * Reset once cell (not thread-safe, for testing).
 * @param cell Once cell
 */
void vj_once_reset(VjOnceCell* cell);

// ============================================================================
// Lazy Pointer
// ============================================================================

/** Lazy pointer (deferred allocation) */
struct VjLazyPtr {
    atomic_int state;           /**< Initialization state */
    void* ptr;                  /**< Lazy-allocated pointer */
    size_t size;                /**< Allocation size */
};

/** Static initializer for VjLazyPtr */
#define VJ_LAZY_PTR_INIT(sz) { 0, nullptr, (sz) }

/**
 * Get lazy pointer, allocating if needed.
 * @param lazy Lazy pointer
 * @return Allocated pointer or NULL
 */
void* vj_lazy_ptr_get(VjLazyPtr* lazy);

/**
 * Get lazy pointer if already allocated.
 * @param lazy Lazy pointer
 * @return Pointer or NULL if not allocated
 */
void* vj_lazy_ptr_get_if_ready(const VjLazyPtr* lazy);

/**
 * Free lazy pointer.
 * @param lazy Lazy pointer
 */
void vj_lazy_ptr_free(VjLazyPtr* lazy);

/**
 * Check if lazy pointer is allocated.
 * @param lazy Lazy pointer
 * @return true if allocated
 */
bool vj_lazy_ptr_is_allocated(const VjLazyPtr* lazy);

// ============================================================================
// Lazy Value
// ============================================================================

/** Destructor function type */
using VjDestroyFn = void(void* value);

/** Lazy value with deferred computation */
struct VjLazyValue {
    atomic_int state;           /**< Initialization state */
    void* value;                /**< Computed value */
    VjInitFn* compute_fn;       /**< Computation function */
    void* context;              /**< Context for compute_fn */
    VjDestroyFn* destroy_fn;    /**< Optional destructor */
};

/**
 * Initialize a lazy value.
 * @param compute_fn Function to compute value
 * @param context Context for computation
 * @param destroy_fn Optional destructor (or NULL)
 */
void vj_lazy_init(VjLazyValue* lazy, VjInitFn* compute_fn, void* context,
                  VjDestroyFn* destroy_fn);

/**
 * Get lazy value, computing if needed.
 * @param lazy Lazy value
 * @return Computed value or NULL on error
 */
void* vj_lazy_get(VjLazyValue* lazy);

/**
 * Get lazy value if already computed.
 * @param lazy Lazy value
 * @return Value or NULL if not computed
 */
void* vj_lazy_get_if_ready(const VjLazyValue* lazy);

/**
 * Force recomputation of lazy value.
 * @param lazy Lazy value
 * @return Recomputed value
 */
void* vj_lazy_force(VjLazyValue* lazy);

/**
 * Destroy lazy value and free resources.
 * @param lazy Lazy value
 */
void vj_lazy_destroy(VjLazyValue* lazy);

// ============================================================================
// Lazy Array
// ============================================================================

/** Element initializer */
using VjElemInitFn = void*(size_t index, void* ctx);

/** Lazy array with on-demand element initialization */
struct VjLazyArray {
    void** elements;            /**< Element array */
    atomic_int* states;         /**< Element states */
    size_t capacity;            /**< Array capacity */
    size_t elem_size;           /**< Element size (0 for pointers) */
    VjElemInitFn* init_fn;      /**< Element initializer */
    void* init_ctx;             /**< Initializer context */
    VjDestroyFn* destroy_fn;    /**< Element destructor */
};

/**
 * Create a lazy array.
 * @param capacity Array capacity
 * @param elem_size Element size (0 for pointer elements)
 * @param init_fn Element initializer
 * @param init_ctx Initializer context
 * @param destroy_fn Element destructor (or NULL)
 * @return Lazy array or NULL on failure
 */
VjLazyArray* vj_lazy_array_create(size_t capacity, size_t elem_size,
                                  VjElemInitFn* init_fn, void* init_ctx,
                                  VjDestroyFn* destroy_fn);

/**
 * Destroy a lazy array.
 * @param array Array to destroy
 */
void vj_lazy_array_destroy(VjLazyArray* array);

/**
 * Get element at index, initializing if needed.
 * @param array Lazy array
 * @param index Element index
 * @return Element or NULL on error
 */
void* vj_lazy_array_get(VjLazyArray* array, size_t index);

/**
 * Get element if already initialized.
 * @param array Lazy array
 * @param index Element index
 * @return Element or NULL if not initialized
 */
void* vj_lazy_array_get_if_ready(const VjLazyArray* array, size_t index);

/**
 * Check if element is initialized.
 * @param array Lazy array
 * @param index Element index
 * @return true if initialized
 */
bool vj_lazy_array_is_ready(const VjLazyArray* array, size_t index);

/**
 * Count initialized elements.
 * @param array Lazy array
 * @return Number of initialized elements
 */
size_t vj_lazy_array_count_ready(const VjLazyArray* array);

/**
 * Prefetch elements (initialize eagerly).
 * @param array Lazy array
 * @param start Start index
 * @param count Number of elements
 */
void vj_lazy_array_prefetch(VjLazyArray* array, size_t start, size_t count);

// ============================================================================
// Lazy Singleton
// ============================================================================

/** Lazy singleton instance holder */
struct VjLazySingleton {
    VjOnceCell cell;            /**< Once cell for initialization */
    VjDestroyFn* destroy_fn;    /**< Destructor */
    struct VjLazySingleton* next; /**< Link for cleanup list */
};

/**
 * Get or create singleton instance.
 * @param singleton Singleton holder
 * @param init_fn Initialization function
 * @param ctx Initialization context
 * @param destroy_fn Destructor (or NULL)
 * @return Singleton instance
 */
void* vj_singleton_get(VjLazySingleton* singleton,
                       VjInitFn* init_fn, void* ctx,
                       VjDestroyFn* destroy_fn);

/**
 * Destroy a specific singleton.
 * @param singleton Singleton to destroy
 */
void vj_singleton_destroy(VjLazySingleton* singleton);

/**
 * Destroy all registered singletons.
 * Call at program exit.
 */
void vj_singleton_destroy_all(void);

// ============================================================================
// Static Lazy Macros
// ============================================================================

/**
 * Declare a lazy static variable.
 * Usage: VJ_LAZY_STATIC(MyType, my_instance, init_func, ctx)
 */
#define VJ_LAZY_STATIC(type, name, init_fn, ctx) \
    static VjOnceCell name##_cell = VJ_ONCE_CELL_INIT; \
    static inline type* name##_get(void) { \
        return (type*)vj_once_get(&name##_cell, (VjInitFn*)(init_fn), (ctx)); \
    }

/**
 * Lazy thread-local storage.
 */
#define VJ_LAZY_THREAD_LOCAL(type, name, init_fn, ctx) \
    static _Thread_local VjOnceCell name##_cell = VJ_ONCE_CELL_INIT; \
    static inline type* name##_get(void) { \
        return (type*)vj_once_get(&name##_cell, (VjInitFn*)(init_fn), (ctx)); \
    }

// ============================================================================
// Deferred Initialization
// ============================================================================

/** Deferred task */
struct VjDeferredTask {
    VjInitFn* fn;               /**< Task function */
    void* ctx;                  /**< Task context */
    struct VjDeferredTask* next; /**< Next in queue */
};

/** Deferred initialization queue */
struct VjDeferredQueue {
    VjDeferredTask* head;       /**< Queue head */
    VjDeferredTask* tail;       /**< Queue tail */
    size_t count;               /**< Task count */
    bool processed;             /**< Has been processed */
};

/**
 * Create a deferred queue.
 * @return New queue or NULL
 */
VjDeferredQueue* vj_deferred_create(void);

/**
 * Destroy a deferred queue.
 * @param queue Queue to destroy
 */
void vj_deferred_destroy(VjDeferredQueue* queue);

/**
 * Add task to deferred queue.
 * @param queue Deferred queue
 * @param fn Task function
 * @param ctx Task context
 * @return true on success
 */
bool vj_deferred_add(VjDeferredQueue* queue, VjInitFn* fn, void* ctx);

/**
 * Process all deferred tasks.
 * @param queue Queue to process
 */
void vj_deferred_process(VjDeferredQueue* queue);

/**
 * Get count of pending tasks.
 * @param queue Deferred queue
 * @return Task count
 */
size_t vj_deferred_count(const VjDeferredQueue* queue);

#endif /* VJ_LAZY_INIT_H */
