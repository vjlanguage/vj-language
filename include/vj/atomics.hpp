/**
 * @file atomics.h
 * @brief Atomic operations for lock-free programming
 * 
 * Provides portable atomic operations for various data types including
 * integers, pointers, and booleans. Supports multiple memory ordering
 * options for fine-grained control over synchronization.
 */

#ifndef VJ_ATOMICS_HPP
#define VJ_ATOMICS_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Memory Ordering
// ============================================================================

/**
 * Memory ordering options for atomic operations
 */
enum VjMemoryOrder {
    VJ_MO_RELAXED,    // No ordering constraints
    VJ_MO_CONSUME,    // Data dependency ordering (deprecated, treat as acquire)
    VJ_MO_ACQUIRE,    // Acquire semantics (reads cannot move before)
    VJ_MO_RELEASE,    // Release semantics (writes cannot move after)
    VJ_MO_ACQ_REL,    // Both acquire and release
    VJ_MO_SEQ_CST     // Sequentially consistent (strongest)
};

// ============================================================================
// Atomic Types
// ============================================================================

/**
 * Atomic boolean
 */
struct VjAtomicBool {
    volatile int value;
};

/**
 * Atomic 32-bit signed integer
 */
struct VjAtomicInt32 {
    volatile int32_t value;
};

/**
 * Atomic 32-bit unsigned integer
 */
struct VjAtomicUint32 {
    volatile uint32_t value;
};

/**
 * Atomic 64-bit signed integer
 */
struct VjAtomicInt64 {
    volatile int64_t value;
};

/**
 * Atomic 64-bit unsigned integer
 */
struct VjAtomicUint64 {
    volatile uint64_t value;
};

/**
 * Atomic size_t
 */
struct VjAtomicSize {
    volatile size_t value;
};

/**
 * Atomic pointer
 */
struct VjAtomicPtr {
    void* volatile value;
};

/**
 * Atomic flag (for spinlocks)
 */
struct VjAtomicFlag {
    volatile int flag;
};

// ============================================================================
// Initialization
// ============================================================================

/**
 * Initialize atomic bool
 */
void vj_atomic_bool_init(VjAtomicBool* a, bool value);

/**
 * Initialize atomic int32
 */
void vj_atomic_int32_init(VjAtomicInt32* a, int32_t value);

/**
 * Initialize atomic uint32
 */
void vj_atomic_uint32_init(VjAtomicUint32* a, uint32_t value);

/**
 * Initialize atomic int64
 */
void vj_atomic_int64_init(VjAtomicInt64* a, int64_t value);

/**
 * Initialize atomic uint64
 */
void vj_atomic_uint64_init(VjAtomicUint64* a, uint64_t value);

/**
 * Initialize atomic size
 */
void vj_atomic_size_init(VjAtomicSize* a, size_t value);

/**
 * Initialize atomic pointer
 */
void vj_atomic_ptr_init(VjAtomicPtr* a, void* value);

/**
 * Initialize atomic flag (to clear state)
 */
void vj_atomic_flag_init(VjAtomicFlag* flag);

// ============================================================================
// Atomic Bool Operations
// ============================================================================

/**
 * Load atomic bool
 */
bool vj_atomic_bool_load(const VjAtomicBool* a, VjMemoryOrder order);

/**
 * Store atomic bool
 */
void vj_atomic_bool_store(VjAtomicBool* a, bool value, VjMemoryOrder order);

/**
 * Exchange atomic bool
 */
bool vj_atomic_bool_exchange(VjAtomicBool* a, bool desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic bool (strong)
 */
bool vj_atomic_bool_compare_exchange_strong(VjAtomicBool* a, bool* expected,
                                            bool desired, VjMemoryOrder success,
                                            VjMemoryOrder failure);

/**
 * Compare and exchange atomic bool (weak)
 */
bool vj_atomic_bool_compare_exchange_weak(VjAtomicBool* a, bool* expected,
                                          bool desired, VjMemoryOrder success,
                                          VjMemoryOrder failure);

// ============================================================================
// Atomic Int32 Operations
// ============================================================================

/**
 * Load atomic int32
 */
int32_t vj_atomic_int32_load(const VjAtomicInt32* a, VjMemoryOrder order);

/**
 * Store atomic int32
 */
void vj_atomic_int32_store(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

/**
 * Exchange atomic int32
 */
int32_t vj_atomic_int32_exchange(VjAtomicInt32* a, int32_t desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic int32 (strong)
 */
bool vj_atomic_int32_compare_exchange_strong(VjAtomicInt32* a, int32_t* expected,
                                             int32_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure);

/**
 * Compare and exchange atomic int32 (weak)
 */
bool vj_atomic_int32_compare_exchange_weak(VjAtomicInt32* a, int32_t* expected,
                                           int32_t desired, VjMemoryOrder success,
                                           VjMemoryOrder failure);

/**
 * Fetch and add atomic int32
 */
int32_t vj_atomic_int32_fetch_add(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

/**
 * Fetch and subtract atomic int32
 */
int32_t vj_atomic_int32_fetch_sub(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

/**
 * Fetch and bitwise AND atomic int32
 */
int32_t vj_atomic_int32_fetch_and(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

/**
 * Fetch and bitwise OR atomic int32
 */
int32_t vj_atomic_int32_fetch_or(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

/**
 * Fetch and bitwise XOR atomic int32
 */
int32_t vj_atomic_int32_fetch_xor(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);

// ============================================================================
// Atomic Uint32 Operations
// ============================================================================

/**
 * Load atomic uint32
 */
uint32_t vj_atomic_uint32_load(const VjAtomicUint32* a, VjMemoryOrder order);

/**
 * Store atomic uint32
 */
void vj_atomic_uint32_store(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);

/**
 * Exchange atomic uint32
 */
uint32_t vj_atomic_uint32_exchange(VjAtomicUint32* a, uint32_t desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic uint32 (strong)
 */
bool vj_atomic_uint32_compare_exchange_strong(VjAtomicUint32* a, uint32_t* expected,
                                              uint32_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure);

/**
 * Fetch and add atomic uint32
 */
uint32_t vj_atomic_uint32_fetch_add(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);

/**
 * Fetch and subtract atomic uint32
 */
uint32_t vj_atomic_uint32_fetch_sub(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);

// ============================================================================
// Atomic Int64 Operations
// ============================================================================

/**
 * Load atomic int64
 */
int64_t vj_atomic_int64_load(const VjAtomicInt64* a, VjMemoryOrder order);

/**
 * Store atomic int64
 */
void vj_atomic_int64_store(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);

/**
 * Exchange atomic int64
 */
int64_t vj_atomic_int64_exchange(VjAtomicInt64* a, int64_t desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic int64 (strong)
 */
bool vj_atomic_int64_compare_exchange_strong(VjAtomicInt64* a, int64_t* expected,
                                             int64_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure);

/**
 * Fetch and add atomic int64
 */
int64_t vj_atomic_int64_fetch_add(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);

/**
 * Fetch and subtract atomic int64
 */
int64_t vj_atomic_int64_fetch_sub(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);

// ============================================================================
// Atomic Uint64 Operations
// ============================================================================

/**
 * Load atomic uint64
 */
uint64_t vj_atomic_uint64_load(const VjAtomicUint64* a, VjMemoryOrder order);

/**
 * Store atomic uint64
 */
void vj_atomic_uint64_store(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);

/**
 * Exchange atomic uint64
 */
uint64_t vj_atomic_uint64_exchange(VjAtomicUint64* a, uint64_t desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic uint64 (strong)
 */
bool vj_atomic_uint64_compare_exchange_strong(VjAtomicUint64* a, uint64_t* expected,
                                              uint64_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure);

/**
 * Fetch and add atomic uint64
 */
uint64_t vj_atomic_uint64_fetch_add(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);

/**
 * Fetch and subtract atomic uint64
 */
uint64_t vj_atomic_uint64_fetch_sub(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);

// ============================================================================
// Atomic Size Operations
// ============================================================================

/**
 * Load atomic size
 */
size_t vj_atomic_size_load(const VjAtomicSize* a, VjMemoryOrder order);

/**
 * Store atomic size
 */
void vj_atomic_size_store(VjAtomicSize* a, size_t value, VjMemoryOrder order);

/**
 * Exchange atomic size
 */
size_t vj_atomic_size_exchange(VjAtomicSize* a, size_t desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic size (strong)
 */
bool vj_atomic_size_compare_exchange_strong(VjAtomicSize* a, size_t* expected,
                                            size_t desired, VjMemoryOrder success,
                                            VjMemoryOrder failure);

/**
 * Fetch and add atomic size
 */
size_t vj_atomic_size_fetch_add(VjAtomicSize* a, size_t value, VjMemoryOrder order);

/**
 * Fetch and subtract atomic size
 */
size_t vj_atomic_size_fetch_sub(VjAtomicSize* a, size_t value, VjMemoryOrder order);

// ============================================================================
// Atomic Pointer Operations
// ============================================================================

/**
 * Load atomic pointer
 */
void* vj_atomic_ptr_load(const VjAtomicPtr* a, VjMemoryOrder order);

/**
 * Store atomic pointer
 */
void vj_atomic_ptr_store(VjAtomicPtr* a, void* value, VjMemoryOrder order);

/**
 * Exchange atomic pointer
 */
void* vj_atomic_ptr_exchange(VjAtomicPtr* a, void* desired, VjMemoryOrder order);

/**
 * Compare and exchange atomic pointer (strong)
 */
bool vj_atomic_ptr_compare_exchange_strong(VjAtomicPtr* a, void** expected,
                                           void* desired, VjMemoryOrder success,
                                           VjMemoryOrder failure);

/**
 * Compare and exchange atomic pointer (weak)
 */
bool vj_atomic_ptr_compare_exchange_weak(VjAtomicPtr* a, void** expected,
                                         void* desired, VjMemoryOrder success,
                                         VjMemoryOrder failure);

// ============================================================================
// Atomic Flag Operations (for spinlocks)
// ============================================================================

/**
 * Test and set atomic flag
 * @return Previous value (true if was set)
 */
bool vj_atomic_flag_test_and_set(VjAtomicFlag* flag, VjMemoryOrder order);

/**
 * Clear atomic flag
 */
void vj_atomic_flag_clear(VjAtomicFlag* flag, VjMemoryOrder order);

// ============================================================================
// Memory Fence Operations
// ============================================================================

/**
 * Thread fence (memory barrier)
 */
void vj_atomic_thread_fence(VjMemoryOrder order);

/**
 * Signal fence (for signal handlers)
 */
void vj_atomic_signal_fence(VjMemoryOrder order);

// ============================================================================
// Spinlock (using atomic flag)
// ============================================================================

struct VjSpinlock {
    VjAtomicFlag flag;
};

/**
 * Initialize spinlock
 */
void vj_spinlock_init(VjSpinlock* lock);

/**
 * Acquire spinlock (spin until acquired)
 */
void vj_spinlock_lock(VjSpinlock* lock);

/**
 * Try to acquire spinlock
 * @return true if acquired, false otherwise
 */
bool vj_spinlock_trylock(VjSpinlock* lock);

/**
 * Release spinlock
 */
void vj_spinlock_unlock(VjSpinlock* lock);

// ============================================================================
// Ticket Lock (fairer spinlock)
// ============================================================================

struct VjTicketLock {
    VjAtomicUint32 ticket;   // Next ticket number
    VjAtomicUint32 serving;  // Currently serving ticket
};

/**
 * Initialize ticket lock
 */
void vj_ticket_lock_init(VjTicketLock* lock);

/**
 * Acquire ticket lock
 */
void vj_ticket_lock_lock(VjTicketLock* lock);

/**
 * Try to acquire ticket lock
 * @return true if acquired, false otherwise
 */
bool vj_ticket_lock_trylock(VjTicketLock* lock);

/**
 * Release ticket lock
 */
void vj_ticket_lock_unlock(VjTicketLock* lock);

// ============================================================================
// Read-Write Spinlock
// ============================================================================

struct VjRWSpinlock {
    VjAtomicInt32 state;  // <0 = writer, 0 = free, >0 = reader count
};

/**
 * Initialize RW spinlock
 */
void vj_rw_spinlock_init(VjRWSpinlock* lock);

/**
 * Acquire read lock
 */
void vj_rw_spinlock_read_lock(VjRWSpinlock* lock);

/**
 * Try to acquire read lock
 * @return true if acquired
 */
bool vj_rw_spinlock_try_read_lock(VjRWSpinlock* lock);

/**
 * Release read lock
 */
void vj_rw_spinlock_read_unlock(VjRWSpinlock* lock);

/**
 * Acquire write lock
 */
void vj_rw_spinlock_write_lock(VjRWSpinlock* lock);

/**
 * Try to acquire write lock
 * @return true if acquired
 */
bool vj_rw_spinlock_try_write_lock(VjRWSpinlock* lock);

/**
 * Release write lock
 */
void vj_rw_spinlock_write_unlock(VjRWSpinlock* lock);

// ============================================================================
// Sequence Lock (optimistic reader lock)
// ============================================================================

struct VjSeqLock {
    VjAtomicUint32 sequence;  // Odd = writer active, even = stable
};

/**
 * Initialize sequence lock
 */
void vj_seqlock_init(VjSeqLock* lock);

/**
 * Begin write (acquire write lock)
 */
void vj_seqlock_write_lock(VjSeqLock* lock);

/**
 * End write (release write lock)
 */
void vj_seqlock_write_unlock(VjSeqLock* lock);

/**
 * Begin read (returns sequence number)
 */
uint32_t vj_seqlock_read_begin(const VjSeqLock* lock);

/**
 * Validate read (returns true if read was consistent)
 */
bool vj_seqlock_read_validate(const VjSeqLock* lock, uint32_t start_seq);

// ============================================================================
// Hazard Pointer (for safe memory reclamation)
// ============================================================================

#define VJ_HAZARD_POINTERS_PER_THREAD 2
#define VJ_MAX_HAZARD_THREADS 64

struct VjHazardPointer {
    VjAtomicPtr ptr;
    struct VjHazardPointer* next;
};

struct VjHazardDomain {
    VjHazardPointer* head;
    VjAtomicSize count;
    VjSpinlock lock;
};

/**
 * Initialize hazard pointer domain
 */
void vj_hazard_domain_init(VjHazardDomain* domain);

/**
 * Destroy hazard pointer domain
 */
void vj_hazard_domain_destroy(VjHazardDomain* domain);

/**
 * Acquire a hazard pointer slot
 */
VjHazardPointer* vj_hazard_acquire(VjHazardDomain* domain);

/**
 * Release a hazard pointer slot
 */
void vj_hazard_release(VjHazardDomain* domain, VjHazardPointer* hp);

/**
 * Protect a pointer using hazard pointer
 */
void vj_hazard_protect(VjHazardPointer* hp, void* ptr);

/**
 * Clear hazard pointer protection
 */
void vj_hazard_clear(VjHazardPointer* hp);

/**
 * Check if pointer is protected by any hazard pointer
 */
bool vj_hazard_is_protected(VjHazardDomain* domain, void* ptr);

// ============================================================================
// Epoch-Based Reclamation
// ============================================================================

struct VjEpochDomain {
    VjAtomicUint64 global_epoch;
    VjAtomicUint64 thread_epochs[VJ_MAX_HAZARD_THREADS];
    VjAtomicBool active[VJ_MAX_HAZARD_THREADS];
};

/**
 * Initialize epoch domain
 */
void vj_epoch_domain_init(VjEpochDomain* domain);

/**
 * Register current thread with epoch domain
 * @return Thread ID for this domain
 */
int vj_epoch_register(VjEpochDomain* domain);

/**
 * Unregister thread from epoch domain
 */
void vj_epoch_unregister(VjEpochDomain* domain, int thread_id);

/**
 * Enter critical section (protects reads)
 */
void vj_epoch_enter(VjEpochDomain* domain, int thread_id);

/**
 * Exit critical section
 */
void vj_epoch_exit(VjEpochDomain* domain, int thread_id);

/**
 * Try to advance global epoch
 * @return true if epoch was advanced
 */
bool vj_epoch_try_advance(VjEpochDomain* domain);

/**
 * Get current global epoch
 */
uint64_t vj_epoch_current(const VjEpochDomain* domain);

/**
 * Check if epoch is safe for reclamation
 */
bool vj_epoch_is_safe(VjEpochDomain* domain, uint64_t epoch);


#endif /* VJ_ATOMICS_H */
