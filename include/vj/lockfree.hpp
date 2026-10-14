/**
 * @file lockfree.h
 * @brief Lock-free data structures for concurrent programming
 * 
 * Provides high-performance lock-free data structures including:
 * - MPMC (Multi-Producer Multi-Consumer) bounded queue
 * - Lock-free stack (Treiber stack)
 * - Lock-free linked list
 * - Concurrent hash map (striped locking with lock-free reads)
 */

#ifndef VJ_LOCKFREE_HPP
#define VJ_LOCKFREE_HPP

#include "vj/atomics.hpp"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// MPMC Bounded Queue
// ============================================================================

/**
 * Cell in the MPMC queue
 */
struct VjMPMCCell {
    VjAtomicSize sequence;
    uint64_t data;
};

/**
 * Multi-Producer Multi-Consumer bounded queue
 * 
 * Lock-free and wait-free for enqueue/dequeue operations.
 * Uses Dmitry Vyukov's algorithm.
 */
struct VjMPMCQueue {
    VjMPMCCell* buffer;
    size_t mask;            // capacity - 1 (capacity must be power of 2)
    VjAtomicSize enqueue_pos;
    VjAtomicSize dequeue_pos;
    size_t capacity;
};

/**
 * Initialize MPMC queue
 * @param capacity Must be power of 2
 * @return true on success
 */
bool vj_mpmc_queue_init(VjMPMCQueue* queue, size_t capacity);

/**
 * Destroy MPMC queue
 */
void vj_mpmc_queue_destroy(VjMPMCQueue* queue);

/**
 * Enqueue a value (non-blocking)
 * @return true if successful, false if queue is full
 */
bool vj_mpmc_queue_enqueue(VjMPMCQueue* queue, uint64_t value);

/**
 * Dequeue a value (non-blocking)
 * @return true if successful, false if queue is empty
 */
bool vj_mpmc_queue_dequeue(VjMPMCQueue* queue, uint64_t* out_value);

/**
 * Check if queue is empty (approximate)
 */
bool vj_mpmc_queue_is_empty(const VjMPMCQueue* queue);

/**
 * Check if queue is full (approximate)
 */
bool vj_mpmc_queue_is_full(const VjMPMCQueue* queue);

/**
 * Get approximate size
 */
size_t vj_mpmc_queue_size(const VjMPMCQueue* queue);

// ============================================================================
// Lock-Free Stack (Treiber Stack)
// ============================================================================

/**
 * Node in the lock-free stack
 */
struct VjLFStackNode {
    struct VjLFStackNode* next;
    uint64_t data;
};

/**
 * Tagged pointer to handle ABA problem
 */
struct VjLFStackHead {
    VjLFStackNode* ptr;
    size_t tag;
};

/**
 * Lock-free stack using Treiber's algorithm
 */
struct VjLFStack {
    VjAtomicPtr head;           // Points to tagged head
    VjAtomicSize count;         // Approximate count
    VjAtomicSize tag;           // ABA counter
    VjHazardDomain hazard;      // For safe memory reclamation
};

/**
 * Initialize lock-free stack
 */
void vj_lf_stack_init(VjLFStack* stack);

/**
 * Destroy lock-free stack (frees all nodes)
 */
void vj_lf_stack_destroy(VjLFStack* stack);

/**
 * Push a value onto the stack
 * @return true on success, false on memory allocation failure
 */
bool vj_lf_stack_push(VjLFStack* stack, uint64_t value);

/**
 * Pop a value from the stack
 * @return true if successful, false if stack is empty
 */
bool vj_lf_stack_pop(VjLFStack* stack, uint64_t* out_value);

/**
 * Check if stack is empty (approximate)
 */
bool vj_lf_stack_is_empty(const VjLFStack* stack);

/**
 * Get approximate size
 */
size_t vj_lf_stack_size(const VjLFStack* stack);

// ============================================================================
// Lock-Free Singly Linked List
// ============================================================================

/**
 * Node in the lock-free list
 */
struct VjLFListNode {
    VjAtomicPtr next;           // Pointer with mark bit for deletion
    uint64_t key;               // Key for ordering
    uint64_t value;             // Associated value
};

/**
 * Lock-free sorted linked list (Harris list)
 */
struct VjLFList {
    VjLFListNode* head;         // Sentinel head
    VjLFListNode* tail;         // Sentinel tail
    VjAtomicSize count;
    VjHazardDomain hazard;
};

/**
 * Initialize lock-free list
 */
bool vj_lf_list_init(VjLFList* list);

/**
 * Destroy lock-free list
 */
void vj_lf_list_destroy(VjLFList* list);

/**
 * Insert a key-value pair
 * @return true if inserted, false if key already exists
 */
bool vj_lf_list_insert(VjLFList* list, uint64_t key, uint64_t value);

/**
 * Find a value by key
 * @return true if found
 */
bool vj_lf_list_find(VjLFList* list, uint64_t key, uint64_t* out_value);

/**
 * Delete a key
 * @return true if deleted, false if not found
 */
bool vj_lf_list_delete(VjLFList* list, uint64_t key);

/**
 * Check if list contains key
 */
bool vj_lf_list_contains(VjLFList* list, uint64_t key);

/**
 * Get approximate size
 */
size_t vj_lf_list_size(const VjLFList* list);

// ============================================================================
// Concurrent Hash Map (Lock-striping with lock-free reads)
// ============================================================================

/**
 * Entry in the concurrent hash map
 */
struct VjConcurrentMapEntry {
    VjAtomicPtr next;           // Next entry in bucket
    uint64_t key;
    VjAtomicUint64 value;       // Atomic for lock-free reads
    VjAtomicBool deleted;       // Tombstone marker
};

/**
 * Bucket in the concurrent hash map
 */
struct VjConcurrentMapBucket {
    VjAtomicPtr head;           // First entry in bucket
    VjSpinlock lock;            // Per-bucket lock for writes
};

/**
 * Concurrent hash map with lock-striping
 */
struct VjConcurrentMap {
    VjConcurrentMapBucket* buckets;
    size_t num_buckets;
    size_t bucket_mask;         // num_buckets - 1 (power of 2)
    VjAtomicSize count;         // Total entries
    VjAtomicSize deleted_count; // Tombstone count
};

/**
 * Initialize concurrent hash map
 * @param num_buckets Must be power of 2
 */
bool vj_concurrent_map_init(VjConcurrentMap* map, size_t num_buckets);

/**
 * Destroy concurrent hash map
 */
void vj_concurrent_map_destroy(VjConcurrentMap* map);

/**
 * Put a key-value pair (insert or update)
 * @return true on success
 */
bool vj_concurrent_map_put(VjConcurrentMap* map, uint64_t key, uint64_t value);

/**
 * Get a value by key (lock-free)
 * @return true if found
 */
bool vj_concurrent_map_get(VjConcurrentMap* map, uint64_t key, uint64_t* out_value);

/**
 * Delete a key
 * @return true if deleted
 */
bool vj_concurrent_map_delete(VjConcurrentMap* map, uint64_t key);

/**
 * Check if key exists (lock-free)
 */
bool vj_concurrent_map_contains(VjConcurrentMap* map, uint64_t key);

/**
 * Get approximate size
 */
size_t vj_concurrent_map_size(const VjConcurrentMap* map);

/**
 * Compare and set atomically
 * @return true if value was expected and was updated
 */
bool vj_concurrent_map_compare_and_set(VjConcurrentMap* map, uint64_t key,
                                       uint64_t expected, uint64_t new_value);

/**
 * Get or put (atomically)
 * @return existing value if key exists, otherwise puts new value and returns it
 */
uint64_t vj_concurrent_map_get_or_put(VjConcurrentMap* map, uint64_t key, uint64_t value);

// ============================================================================
// Work-Stealing Deque
// ============================================================================

/**
 * Work-stealing deque for task scheduling
 * Owner can push/pop from bottom, thieves can steal from top
 */
struct VjWorkStealingDeque {
    uint64_t* buffer;
    VjAtomicSize top;           // Thieves steal from here
    VjAtomicSize bottom;        // Owner pushes/pops here
    size_t capacity;
    size_t mask;
};

/**
 * Initialize work-stealing deque
 * @param capacity Must be power of 2
 */
bool vj_ws_deque_init(VjWorkStealingDeque* deque, size_t capacity);

/**
 * Destroy work-stealing deque
 */
void vj_ws_deque_destroy(VjWorkStealingDeque* deque);

/**
 * Push to bottom (owner only)
 * @return true on success, false if full
 */
bool vj_ws_deque_push(VjWorkStealingDeque* deque, uint64_t value);

/**
 * Pop from bottom (owner only)
 * @return true if got value, false if empty
 */
bool vj_ws_deque_pop(VjWorkStealingDeque* deque, uint64_t* out_value);

/**
 * Steal from top (thieves)
 * @return true if got value, false if empty or contention
 */
bool vj_ws_deque_steal(VjWorkStealingDeque* deque, uint64_t* out_value);

/**
 * Check if empty (approximate)
 */
bool vj_ws_deque_is_empty(const VjWorkStealingDeque* deque);

/**
 * Get approximate size
 */
size_t vj_ws_deque_size(const VjWorkStealingDeque* deque);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Check if a number is a power of 2
 */
static inline bool vj_is_power_of_2(size_t n) {
    return n && !(n & (n - 1));
}

/**
 * Round up to next power of 2
 */
static inline size_t vj_next_power_of_2(size_t n) {
    if (n == 0) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}


#endif /* VJ_LOCKFREE_H */
