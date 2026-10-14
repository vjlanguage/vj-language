/**
 * @file lockfree.cpp
 * @brief Implementation of lock-free data structures
 */

#include "vj/runtime/lockfree_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/lockfree.hpp"
#include "vj/atomics.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <bit>

namespace vj::runtime::detail {

bool lf_stack_pop_state(VjLFStack* stack, uint64_t* out_value);

// ============================================================================
// MPMC Bounded Queue Implementation
// ============================================================================

bool mpmc_queue_init_state(VjMPMCQueue* queue, size_t capacity) {
    if (!queue || !vj_is_power_of_2(capacity)) {
        return false;
    }
    
    queue->buffer = static_cast<decltype(queue->buffer)>(vj_heap_alloc(capacity * sizeof(VjMPMCCell)));
    if (!queue->buffer) {
        return false;
    }
    
    queue->capacity = capacity;
    queue->mask = capacity - 1;
    vj_atomic_size_init(&queue->enqueue_pos, 0);
    vj_atomic_size_init(&queue->dequeue_pos, 0);
    
    // Initialize all cells
    for (size_t i = 0; i < capacity; i++) {
        vj_atomic_size_init(&queue->buffer[i].sequence, i);
        queue->buffer[i].data = 0;
    }
    
    return true;
}

void mpmc_queue_destroy_state(VjMPMCQueue* queue) {
    if (queue && queue->buffer) {
        vj_heap_free(queue->buffer);
        queue->buffer = nullptr;
    }
}

bool mpmc_queue_enqueue_state(VjMPMCQueue* queue, uint64_t value) {
    VjMPMCCell* cell;
    size_t pos = vj_atomic_size_load(&queue->enqueue_pos, VJ_MO_RELAXED);
    
    for (;;) {
        cell = &queue->buffer[pos & queue->mask];
        size_t const seq = vj_atomic_size_load(&cell->sequence, VJ_MO_ACQUIRE);
        intptr_t const dif = (intptr_t)seq - (intptr_t)pos;

        if (dif == 0) {
            // Cell is ready for write
            if (vj_atomic_size_compare_exchange_strong(&queue->enqueue_pos, &pos, pos + 1,
                                                       VJ_MO_RELAXED, VJ_MO_RELAXED)) {
                break;
            }
        } else if (dif < 0) {
            // Queue is full
            return false;
        } else {
            // Another producer got ahead, retry
            pos = vj_atomic_size_load(&queue->enqueue_pos, VJ_MO_RELAXED);
        }
    }
    
    cell->data = value;
    vj_atomic_size_store(&cell->sequence, pos + 1, VJ_MO_RELEASE);
    return true;
}

bool mpmc_queue_dequeue_state(VjMPMCQueue* queue, uint64_t* out_value) {
    VjMPMCCell* cell;
    size_t pos = vj_atomic_size_load(&queue->dequeue_pos, VJ_MO_RELAXED);
    
    for (;;) {
        cell = &queue->buffer[pos & queue->mask];
        size_t const seq = vj_atomic_size_load(&cell->sequence, VJ_MO_ACQUIRE);
        intptr_t const dif = (intptr_t)seq - (intptr_t)(pos + 1);

        if (dif == 0) {
            // Cell is ready for read
            if (vj_atomic_size_compare_exchange_strong(&queue->dequeue_pos, &pos, pos + 1,
                                                       VJ_MO_RELAXED, VJ_MO_RELAXED)) {
                break;
            }
        } else if (dif < 0) {
            // Queue is empty
            return false;
        } else {
            // Another consumer got ahead, retry
            pos = vj_atomic_size_load(&queue->dequeue_pos, VJ_MO_RELAXED);
        }
    }
    
    *out_value = cell->data;
    vj_atomic_size_store(&cell->sequence, pos + queue->mask + 1, VJ_MO_RELEASE);
    return true;
}

bool mpmc_queue_is_empty_state(const VjMPMCQueue* queue) {
    size_t const enq = vj_atomic_size_load(&queue->enqueue_pos, VJ_MO_RELAXED);
    size_t const deq = vj_atomic_size_load(&queue->dequeue_pos, VJ_MO_RELAXED);
    return enq == deq;
}

bool mpmc_queue_is_full_state(const VjMPMCQueue* queue) {
    size_t const enq = vj_atomic_size_load(&queue->enqueue_pos, VJ_MO_RELAXED);
    size_t const deq = vj_atomic_size_load(&queue->dequeue_pos, VJ_MO_RELAXED);
    return (enq - deq) >= queue->capacity;
}

size_t mpmc_queue_size_state(const VjMPMCQueue* queue) {
    size_t const enq = vj_atomic_size_load(&queue->enqueue_pos, VJ_MO_RELAXED);
    size_t const deq = vj_atomic_size_load(&queue->dequeue_pos, VJ_MO_RELAXED);
    return enq >= deq ? enq - deq : 0;
}

// ============================================================================
// Lock-Free Stack Implementation
// ============================================================================

void lf_stack_init_state(VjLFStack* stack) {
    vj_atomic_ptr_init(&stack->head, nullptr);
    vj_atomic_size_init(&stack->count, 0);
    vj_atomic_size_init(&stack->tag, 0);
    vj_hazard_domain_init(&stack->hazard);
}

void lf_stack_destroy_state(VjLFStack* stack) {
    // Pop all remaining nodes
    uint64_t dummy;
    while (lf_stack_pop_state(stack, &dummy)) {
        // Just drain the stack
    }
    vj_hazard_domain_destroy(&stack->hazard);
}

bool lf_stack_push_state(VjLFStack* stack, uint64_t value) {
    VjLFStackNode* node = static_cast<VjLFStackNode*>(vj_heap_alloc(sizeof(VjLFStackNode)));
    if (!node) {
        return false;
    }
    
    node->data = value;
    
    VjLFStackNode* old_head;
    do {
        old_head = static_cast<VjLFStackNode*>(vj_atomic_ptr_load(&stack->head, VJ_MO_RELAXED));
        node->next = old_head;
    } while (!vj_atomic_ptr_compare_exchange_weak(&stack->head, (void**)&old_head, node,
                                                   VJ_MO_RELEASE, VJ_MO_RELAXED));
    
    vj_atomic_size_fetch_add(&stack->count, 1, VJ_MO_RELAXED);
    return true;
}

bool lf_stack_pop_state(VjLFStack* stack, uint64_t* out_value) {
    if (!stack || !out_value) return false;
    VjHazardPointer* hp = vj_hazard_acquire(&stack->hazard);
    if (!hp) return false;
    VjLFStackNode* old_head = nullptr;
    VjLFStackNode* new_head = nullptr;
    
    do {
        old_head = static_cast<VjLFStackNode*>(vj_atomic_ptr_load(&stack->head, VJ_MO_ACQUIRE));
        if (!old_head) {
            vj_hazard_release(&stack->hazard, hp);
            return false;
        }
        
        // Protect the node
        vj_hazard_protect(hp, old_head);
        
        // Re-check after protection
        if (old_head != vj_atomic_ptr_load(&stack->head, VJ_MO_ACQUIRE)) {
            continue;
        }
        
        new_head = old_head->next;
    } while (!vj_atomic_ptr_compare_exchange_weak(&stack->head, (void**)&old_head, new_head,
                                                   VJ_MO_ACQ_REL, VJ_MO_RELAXED));
    
    *out_value = old_head->data;
    
    vj_hazard_clear(hp);
    vj_hazard_release(&stack->hazard, hp);
    
    // In a real implementation, we'd defer freeing until safe
    // For simplicity, we free immediately (may have ABA issues under heavy load)
    vj_heap_free(old_head);
    
    vj_atomic_size_fetch_sub(&stack->count, 1, VJ_MO_RELAXED);
    return true;
}

bool lf_stack_is_empty_state(const VjLFStack* stack) {
    return vj_atomic_ptr_load(&stack->head, VJ_MO_RELAXED) == nullptr;
}

size_t lf_stack_size_state(const VjLFStack* stack) {
    return vj_atomic_size_load(&stack->count, VJ_MO_RELAXED);
}

// ============================================================================
// Lock-Free List Implementation
// ============================================================================

// Mark bit utilities (uses lowest bit of pointer)
static inline VjLFListNode* lf_list_get_ptr(void* marked_ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    uintptr_t const raw = reinterpret_cast<uintptr_t>(marked_ptr) & ~uintptr_t{1};
    return std::bit_cast<VjLFListNode*>(raw);
}

static inline bool lf_list_is_marked(void* marked_ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    return ((uintptr_t)marked_ptr & 1) != 0;
}

static inline void* lf_list_mark_ptr(VjLFListNode* ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    uintptr_t const raw = reinterpret_cast<uintptr_t>(ptr) | uintptr_t{1};
    return std::bit_cast<void*>(raw);
}

bool lf_list_init_state(VjLFList* list) {
    list->head = static_cast<decltype(list->head)>(vj_heap_alloc(sizeof(VjLFListNode)));
    list->tail = static_cast<decltype(list->tail)>(vj_heap_alloc(sizeof(VjLFListNode)));
    
    if (!list->head || !list->tail) {
        vj_heap_free(list->head);
        vj_heap_free(list->tail);
        return false;
    }
    
    list->head->key = 0;
    list->tail->key = UINT64_MAX;
    vj_atomic_ptr_init(&list->head->next, list->tail);
    vj_atomic_ptr_init(&list->tail->next, nullptr);
    vj_atomic_size_init(&list->count, 0);
    vj_hazard_domain_init(&list->hazard);
    
    return true;
}

void lf_list_destroy_state(VjLFList* list) {
    VjLFListNode* curr = list->head;
    while (curr) {
        VjLFListNode* next = lf_list_get_ptr(vj_atomic_ptr_load(&curr->next, VJ_MO_RELAXED));
        if (curr != list->head && curr != list->tail) {
            vj_heap_free(curr);
        }
        curr = next;
    }
    vj_heap_free(list->head);
    vj_heap_free(list->tail);
    vj_hazard_domain_destroy(&list->hazard);
}

// Internal search function
static bool lf_list_search(VjLFList* list, uint64_t key, // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
                           VjLFListNode** left, VjLFListNode** right)
{
    if (!list || !list->head || !list->tail || !left || !right) return false;
    VjLFListNode* left_next = list->head;
    
    for (;;) {
        VjLFListNode* t = list->head;
        VjLFListNode* t_next = lf_list_get_ptr(vj_atomic_ptr_load(&t->next, VJ_MO_ACQUIRE));
        *left = t;
        left_next = t_next;
        
        // Find left and right nodes
        do {
            if (!lf_list_is_marked(vj_atomic_ptr_load(&t->next, VJ_MO_RELAXED))) {
                *left = t;
                left_next = t_next;
            }
            t = t_next;
            if (t == list->tail) break;
            t_next = lf_list_get_ptr(vj_atomic_ptr_load(&t->next, VJ_MO_ACQUIRE));
        } while (lf_list_is_marked(vj_atomic_ptr_load(&t->next, VJ_MO_RELAXED)) || t->key < key);
        
        *right = t;
        
        // Check if nodes are adjacent
        if (left_next == *right) {
            if (*right != list->tail && 
                lf_list_is_marked(vj_atomic_ptr_load(&(*right)->next, VJ_MO_RELAXED))) {
                continue;
            }
            return (*right)->key == key;
        }
        
        // Remove marked nodes between left and right
        if (vj_atomic_ptr_compare_exchange_strong(&(*left)->next, (void**)&left_next, *right,
                                                   VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            // Nodes physically removed (would defer free in production)
            if (*right != list->tail && 
                lf_list_is_marked(vj_atomic_ptr_load(&(*right)->next, VJ_MO_RELAXED))) {
                continue;
            }
            return (*right)->key == key;
        }
    }
}

bool lf_list_insert_state(VjLFList* list, uint64_t key, uint64_t value) {
    VjLFListNode* new_node = static_cast<VjLFListNode*>(vj_heap_alloc(sizeof(VjLFListNode)));
    if (!new_node) return false;
    
    new_node->key = key;
    new_node->value = value;
    
    VjLFListNode* left;
    VjLFListNode* right;
    
    for (;;) {
        if (lf_list_search(list, key, &left, &right)) {
            vj_heap_free(new_node);
            return false;  // Key already exists
        }
        
        vj_atomic_ptr_init(&new_node->next, right);
        
        if (vj_atomic_ptr_compare_exchange_strong(&left->next, (void**)&right, new_node,
                                                   VJ_MO_RELEASE, VJ_MO_RELAXED)) {
            vj_atomic_size_fetch_add(&list->count, 1, VJ_MO_RELAXED);
            return true;
        }
    }
}

bool lf_list_find_state(VjLFList* list, uint64_t key, uint64_t* out_value) {
    VjLFListNode* left;
    VjLFListNode* right;
    
    if (lf_list_search(list, key, &left, &right)) {
        if (out_value && right != list->tail) {
            *out_value = right->value;
        }
        return true;
    }
    return false;
}

bool lf_list_delete_state(VjLFList* list, uint64_t key) {
    VjLFListNode* left;
    VjLFListNode* right;
    VjLFListNode* right_next;
    
    for (;;) {
        if (!lf_list_search(list, key, &left, &right)) {
            return false;  // Key not found
        }
        
        right_next = lf_list_get_ptr(vj_atomic_ptr_load(&right->next, VJ_MO_ACQUIRE));
        
        // Logically mark for deletion
        void* marked = lf_list_mark_ptr(right_next);
        if (!vj_atomic_ptr_compare_exchange_strong(&right->next, (void**)&right_next, marked,
                                                    VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            continue;
        }
        
        // Physically remove
        if (vj_atomic_ptr_compare_exchange_strong(&left->next, (void**)&right, right_next,
                                                   VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            // Would defer free in production
        }
        
        vj_atomic_size_fetch_sub(&list->count, 1, VJ_MO_RELAXED);
        return true;
    }
}

bool lf_list_contains_state(VjLFList* list, uint64_t key) {
    return lf_list_find_state(list, key, nullptr);
}

size_t lf_list_size_state(const VjLFList* list) {
    return vj_atomic_size_load(&list->count, VJ_MO_RELAXED);
}

// ============================================================================
// Concurrent Hash Map Implementation
// ============================================================================

static inline size_t hash_key(uint64_t key) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    // Simple hash function (FNV-1a inspired)
    key ^= key >> 33;
    key *= 0xff51afd7ed558ccdULL;
    key ^= key >> 33;
    key *= 0xc4ceb9fe1a85ec53ULL;
    key ^= key >> 33;
    return (size_t)key;
}

bool concurrent_map_init_state(VjConcurrentMap* map, size_t num_buckets) {
    if (!map || !vj_is_power_of_2(num_buckets)) {
        return false;
    }
    
    map->buckets = static_cast<decltype(map->buckets)>(vj_heap_calloc(num_buckets, sizeof(VjConcurrentMapBucket)));
    if (!map->buckets) {
        return false;
    }
    
    map->num_buckets = num_buckets;
    map->bucket_mask = num_buckets - 1;
    vj_atomic_size_init(&map->count, 0);
    vj_atomic_size_init(&map->deleted_count, 0);
    
    for (size_t i = 0; i < num_buckets; i++) {
        vj_atomic_ptr_init(&map->buckets[i].head, nullptr);
        vj_spinlock_init(&map->buckets[i].lock);
    }
    
    return true;
}

void concurrent_map_destroy_state(VjConcurrentMap* map) {
    if (!map || !map->buckets) return;
    
    for (size_t i = 0; i < map->num_buckets; i++) {
        VjConcurrentMapEntry* entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&map->buckets[i].head, VJ_MO_RELAXED));
        while (entry) {
            VjConcurrentMapEntry* next = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_RELAXED));
            vj_heap_free(entry);
            entry = next;
        }
    }
    
    vj_heap_free(map->buckets);
    map->buckets = nullptr;
}

bool concurrent_map_put_state(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    size_t const bucket_idx = hash_key(key) & map->bucket_mask;
    VjConcurrentMapBucket* bucket = &map->buckets[bucket_idx];
    
    vj_spinlock_lock(&bucket->lock);
    
    // Search for existing entry
    VjConcurrentMapEntry* entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    while (entry) {
        if (entry->key == key) {
            if (vj_atomic_bool_load(&entry->deleted, VJ_MO_RELAXED)) {
                // Resurrect deleted entry
                vj_atomic_bool_store(&entry->deleted, false, VJ_MO_RELAXED);
                vj_atomic_size_fetch_sub(&map->deleted_count, 1, VJ_MO_RELAXED);
                vj_atomic_size_fetch_add(&map->count, 1, VJ_MO_RELAXED);
            }
            vj_atomic_uint64_store(&entry->value, value, VJ_MO_RELEASE);
            vj_spinlock_unlock(&bucket->lock);
            return true;
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_RELAXED));
    }
    
    // Insert new entry
    VjConcurrentMapEntry* new_entry = static_cast<VjConcurrentMapEntry*>(vj_heap_alloc(sizeof(VjConcurrentMapEntry)));
    if (!new_entry) {
        vj_spinlock_unlock(&bucket->lock);
        return false;
    }
    
    new_entry->key = key;
    vj_atomic_uint64_init(&new_entry->value, value);
    vj_atomic_bool_init(&new_entry->deleted, false);
    
    VjConcurrentMapEntry* head = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    vj_atomic_ptr_init(&new_entry->next, head);
    vj_atomic_ptr_store(&bucket->head, new_entry, VJ_MO_RELEASE);
    
    vj_atomic_size_fetch_add(&map->count, 1, VJ_MO_RELAXED);
    vj_spinlock_unlock(&bucket->lock);
    return true;
}

bool concurrent_map_get_state(VjConcurrentMap* map, uint64_t key, uint64_t* out_value) {
    size_t const bucket_idx = hash_key(key) & map->bucket_mask;
    VjConcurrentMapBucket const* bucket = &map->buckets[bucket_idx];

    // Lock-free read
    VjConcurrentMapEntry const* entry =
        static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_ACQUIRE));
    while (entry) {
        if (entry->key == key && !vj_atomic_bool_load(&entry->deleted, VJ_MO_ACQUIRE)) {
            if (out_value) {
                *out_value = vj_atomic_uint64_load(&entry->value, VJ_MO_ACQUIRE);
            }
            return true;
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_ACQUIRE));
    }
    
    return false;
}

bool concurrent_map_delete_state(VjConcurrentMap* map, uint64_t key) {
    size_t const bucket_idx = hash_key(key) & map->bucket_mask;
    VjConcurrentMapBucket* bucket = &map->buckets[bucket_idx];
    
    vj_spinlock_lock(&bucket->lock);
    
    VjConcurrentMapEntry* entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    while (entry) {
        if (entry->key == key && !vj_atomic_bool_load(&entry->deleted, VJ_MO_RELAXED)) {
            vj_atomic_bool_store(&entry->deleted, true, VJ_MO_RELEASE);
            vj_atomic_size_fetch_sub(&map->count, 1, VJ_MO_RELAXED);
            vj_atomic_size_fetch_add(&map->deleted_count, 1, VJ_MO_RELAXED);
            vj_spinlock_unlock(&bucket->lock);
            return true;
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_RELAXED));
    }
    
    vj_spinlock_unlock(&bucket->lock);
    return false;
}

bool concurrent_map_contains_state(VjConcurrentMap* map, uint64_t key) {
    return concurrent_map_get_state(map, key, nullptr);
}

size_t concurrent_map_size_state(const VjConcurrentMap* map) {
    return vj_atomic_size_load(&map->count, VJ_MO_RELAXED);
}

bool concurrent_map_compare_and_set_state(VjConcurrentMap* map, uint64_t key,
                                       uint64_t expected, uint64_t new_value) {
    size_t const bucket_idx = hash_key(key) & map->bucket_mask;
    VjConcurrentMapBucket* bucket = &map->buckets[bucket_idx];
    
    vj_spinlock_lock(&bucket->lock);
    
    VjConcurrentMapEntry* entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    while (entry) {
        if (entry->key == key && !vj_atomic_bool_load(&entry->deleted, VJ_MO_RELAXED)) {
            bool const success = vj_atomic_uint64_compare_exchange_strong(
                &entry->value, &expected, new_value, VJ_MO_ACQ_REL, VJ_MO_RELAXED);
            vj_spinlock_unlock(&bucket->lock);
            return success;
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_RELAXED));
    }
    
    vj_spinlock_unlock(&bucket->lock);
    return false;
}

uint64_t concurrent_map_get_or_put_state(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    size_t const bucket_idx = hash_key(key) & map->bucket_mask;
    VjConcurrentMapBucket* bucket = &map->buckets[bucket_idx];
    
    // First try lock-free read
    VjConcurrentMapEntry const* entry =
        static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_ACQUIRE));
    while (entry) {
        if (entry->key == key && !vj_atomic_bool_load(&entry->deleted, VJ_MO_ACQUIRE)) {
            return vj_atomic_uint64_load(&entry->value, VJ_MO_ACQUIRE);
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_ACQUIRE));
    }
    
    // Not found, need to insert
    vj_spinlock_lock(&bucket->lock);
    
    // Re-check under lock
    entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    while (entry) {
        if (entry->key == key && !vj_atomic_bool_load(&entry->deleted, VJ_MO_RELAXED)) {
            uint64_t const existing = vj_atomic_uint64_load(&entry->value, VJ_MO_RELAXED);
            vj_spinlock_unlock(&bucket->lock);
            return existing;
        }
        entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&entry->next, VJ_MO_RELAXED));
    }
    
    // Insert new entry
    VjConcurrentMapEntry* new_entry = static_cast<VjConcurrentMapEntry*>(vj_heap_alloc(sizeof(VjConcurrentMapEntry)));
    if (!new_entry) {
        vj_spinlock_unlock(&bucket->lock);
        return 0;  // Error case
    }
    
    new_entry->key = key;
    vj_atomic_uint64_init(&new_entry->value, value);
    vj_atomic_bool_init(&new_entry->deleted, false);
    
    VjConcurrentMapEntry* head = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load(&bucket->head, VJ_MO_RELAXED));
    vj_atomic_ptr_init(&new_entry->next, head);
    vj_atomic_ptr_store(&bucket->head, new_entry, VJ_MO_RELEASE);
    
    vj_atomic_size_fetch_add(&map->count, 1, VJ_MO_RELAXED);
    vj_spinlock_unlock(&bucket->lock);
    return value;
}

// ============================================================================
// Work-Stealing Deque Implementation
// ============================================================================

bool ws_deque_init_state(VjWorkStealingDeque* deque, size_t capacity) {
    if (!deque || !vj_is_power_of_2(capacity)) {
        return false;
    }
    
    deque->buffer = static_cast<decltype(deque->buffer)>(vj_heap_alloc(capacity * sizeof(uint64_t)));
    if (!deque->buffer) {
        return false;
    }
    
    deque->capacity = capacity;
    deque->mask = capacity - 1;
    vj_atomic_size_init(&deque->top, 0);
    vj_atomic_size_init(&deque->bottom, 0);
    
    return true;
}

void ws_deque_destroy_state(VjWorkStealingDeque* deque) {
    if (deque && deque->buffer) {
        vj_heap_free(deque->buffer);
        deque->buffer = nullptr;
    }
}

bool ws_deque_push_state(VjWorkStealingDeque* deque, uint64_t value) {
    size_t const bottom = vj_atomic_size_load(&deque->bottom, VJ_MO_RELAXED);
    size_t const top = vj_atomic_size_load(&deque->top, VJ_MO_ACQUIRE);

    if (bottom - top >= deque->capacity) {
        return false;  // Full
    }
    
    deque->buffer[bottom & deque->mask] = value;
    vj_atomic_thread_fence(VJ_MO_RELEASE);
    vj_atomic_size_store(&deque->bottom, bottom + 1, VJ_MO_RELAXED);
    return true;
}

bool ws_deque_pop_state(VjWorkStealingDeque* deque, uint64_t* out_value) {
    size_t bottom = vj_atomic_size_load(&deque->bottom, VJ_MO_RELAXED);
    
    if (bottom == 0) {
        return false;
    }
    
    bottom = bottom - 1;
    vj_atomic_size_store(&deque->bottom, bottom, VJ_MO_RELAXED);
    vj_atomic_thread_fence(VJ_MO_SEQ_CST);
    
    size_t top = vj_atomic_size_load(&deque->top, VJ_MO_RELAXED);
    
    if (top <= bottom) {
        // Non-empty
        *out_value = deque->buffer[bottom & deque->mask];
        if (top == bottom) {
            // Last element, race with steal
            if (!vj_atomic_size_compare_exchange_strong(&deque->top, &top, top + 1,
                                                         VJ_MO_SEQ_CST, VJ_MO_RELAXED)) {
                // Lost the race
                vj_atomic_size_store(&deque->bottom, bottom + 1, VJ_MO_RELAXED);
                return false;
            }
            vj_atomic_size_store(&deque->bottom, bottom + 1, VJ_MO_RELAXED);
        }
        return true;
    }  // Empty
    vj_atomic_size_store(&deque->bottom, bottom + 1, VJ_MO_RELAXED);
    return false;
}

bool ws_deque_steal_state(VjWorkStealingDeque* deque, uint64_t* out_value) {
    size_t top = vj_atomic_size_load(&deque->top, VJ_MO_ACQUIRE);
    vj_atomic_thread_fence(VJ_MO_SEQ_CST);
    size_t const bottom = vj_atomic_size_load(&deque->bottom, VJ_MO_ACQUIRE);

    if (top >= bottom) {
        return false;  // Empty
    }
    
    *out_value = deque->buffer[top & deque->mask];
    
    // The compare-exchange result directly represents steal success.
    return vj_atomic_size_compare_exchange_strong(&deque->top, &top, top + 1,
                                                  VJ_MO_SEQ_CST, VJ_MO_RELAXED);
}

bool ws_deque_is_empty_state(const VjWorkStealingDeque* deque) {
    size_t const top = vj_atomic_size_load(&deque->top, VJ_MO_RELAXED);
    size_t const bottom = vj_atomic_size_load(&deque->bottom, VJ_MO_RELAXED);
    return top >= bottom;
}

size_t ws_deque_size_state(const VjWorkStealingDeque* deque) {
    size_t const top = vj_atomic_size_load(&deque->top, VJ_MO_RELAXED);
    size_t const bottom = vj_atomic_size_load(&deque->bottom, VJ_MO_RELAXED);
    return bottom > top ? bottom - top : 0;
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
bool mpmc_queue_init_impl(VjMPMCQueue* queue, size_t capacity) {
    return detail::mpmc_queue_init_state(queue, capacity);
}

void mpmc_queue_destroy_impl(VjMPMCQueue* queue) {
    detail::mpmc_queue_destroy_state(queue);
}

bool mpmc_queue_enqueue_impl(VjMPMCQueue* queue, uint64_t value) {
    return detail::mpmc_queue_enqueue_state(queue, value);
}

bool mpmc_queue_dequeue_impl(VjMPMCQueue* queue, uint64_t* out_value) {
    return detail::mpmc_queue_dequeue_state(queue, out_value);
}

bool mpmc_queue_is_empty_impl(const VjMPMCQueue* queue) {
    return detail::mpmc_queue_is_empty_state(queue);
}

bool mpmc_queue_is_full_impl(const VjMPMCQueue* queue) {
    return detail::mpmc_queue_is_full_state(queue);
}

size_t mpmc_queue_size_impl(const VjMPMCQueue* queue) {
    return detail::mpmc_queue_size_state(queue);
}

void lf_stack_init_impl(VjLFStack* stack) {
    detail::lf_stack_init_state(stack);
}

void lf_stack_destroy_impl(VjLFStack* stack) {
    detail::lf_stack_destroy_state(stack);
}

bool lf_stack_push_impl(VjLFStack* stack, uint64_t value) {
    return detail::lf_stack_push_state(stack, value);
}

bool lf_stack_pop_impl(VjLFStack* stack, uint64_t* out_value) {
    return detail::lf_stack_pop_state(stack, out_value);
}

bool lf_stack_is_empty_impl(const VjLFStack* stack) {
    return detail::lf_stack_is_empty_state(stack);
}

size_t lf_stack_size_impl(const VjLFStack* stack) {
    return detail::lf_stack_size_state(stack);
}

bool lf_list_init_impl(VjLFList* list) {
    return detail::lf_list_init_state(list);
}

void lf_list_destroy_impl(VjLFList* list) {
    detail::lf_list_destroy_state(list);
}

bool lf_list_insert_impl(VjLFList* list, uint64_t key, uint64_t value) {
    return detail::lf_list_insert_state(list, key, value);
}

bool lf_list_find_impl(VjLFList* list, uint64_t key, uint64_t* out_value) {
    return detail::lf_list_find_state(list, key, out_value);
}

bool lf_list_delete_impl(VjLFList* list, uint64_t key) {
    return detail::lf_list_delete_state(list, key);
}

bool lf_list_contains_impl(VjLFList* list, uint64_t key) {
    return detail::lf_list_contains_state(list, key);
}

size_t lf_list_size_impl(const VjLFList* list) {
    return detail::lf_list_size_state(list);
}

bool concurrent_map_init_impl(VjConcurrentMap* map, size_t num_buckets) {
    return detail::concurrent_map_init_state(map, num_buckets);
}

void concurrent_map_destroy_impl(VjConcurrentMap* map) {
    detail::concurrent_map_destroy_state(map);
}

bool concurrent_map_put_impl(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    return detail::concurrent_map_put_state(map, key, value);
}

bool concurrent_map_get_impl(VjConcurrentMap* map, uint64_t key, uint64_t* out_value) {
    return detail::concurrent_map_get_state(map, key, out_value);
}

bool concurrent_map_delete_impl(VjConcurrentMap* map, uint64_t key) {
    return detail::concurrent_map_delete_state(map, key);
}

bool concurrent_map_contains_impl(VjConcurrentMap* map, uint64_t key) {
    return detail::concurrent_map_contains_state(map, key);
}

size_t concurrent_map_size_impl(const VjConcurrentMap* map) {
    return detail::concurrent_map_size_state(map);
}

bool concurrent_map_compare_and_set_impl(VjConcurrentMap* map, uint64_t key,
                                       uint64_t expected, uint64_t new_value) {
    return detail::concurrent_map_compare_and_set_state(map, key, expected, new_value);
}

uint64_t concurrent_map_get_or_put_impl(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    return detail::concurrent_map_get_or_put_state(map, key, value);
}

bool ws_deque_init_impl(VjWorkStealingDeque* deque, size_t capacity) {
    return detail::ws_deque_init_state(deque, capacity);
}

void ws_deque_destroy_impl(VjWorkStealingDeque* deque) {
    detail::ws_deque_destroy_state(deque);
}

bool ws_deque_push_impl(VjWorkStealingDeque* deque, uint64_t value) {
    return detail::ws_deque_push_state(deque, value);
}

bool ws_deque_pop_impl(VjWorkStealingDeque* deque, uint64_t* out_value) {
    return detail::ws_deque_pop_state(deque, out_value);
}

bool ws_deque_steal_impl(VjWorkStealingDeque* deque, uint64_t* out_value) {
    return detail::ws_deque_steal_state(deque, out_value);
}

bool ws_deque_is_empty_impl(const VjWorkStealingDeque* deque) {
    return detail::ws_deque_is_empty_state(deque);
}

size_t ws_deque_size_impl(const VjWorkStealingDeque* deque) {
    return detail::ws_deque_size_state(deque);
}

}  // namespace vj::runtime
