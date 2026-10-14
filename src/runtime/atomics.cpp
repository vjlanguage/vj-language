/**
 * @file atomics.cpp
 * @brief Implementation of atomic operations for lock-free programming
 */

#include "vj/runtime/atomics_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/atomics.hpp"

#include <atomic>
#include <bit>
using memory_order = std::memory_order;
using std::memory_order_relaxed;
using std::memory_order_consume;
using std::memory_order_acquire;
using std::memory_order_release;
using std::memory_order_acq_rel;
using std::memory_order_seq_cst;
using atomic_int = std::atomic<int>;
using atomic_int_least32_t = std::atomic<int32_t>;
using atomic_uint_least32_t = std::atomic<uint32_t>;
using atomic_int_fast64_t = std::atomic<int64_t>;
using atomic_uint_fast64_t = std::atomic<uint64_t>;
using atomic_size_t = std::atomic<size_t>;
using atomic_uintptr_t = std::atomic<uintptr_t>;
using std::atomic_compare_exchange_strong_explicit;
using std::atomic_compare_exchange_weak_explicit;
using std::atomic_exchange_explicit;
using std::atomic_fetch_add_explicit;
using std::atomic_fetch_and_explicit;
using std::atomic_fetch_or_explicit;
using std::atomic_fetch_sub_explicit;
using std::atomic_fetch_xor_explicit;
using std::atomic_init;
using std::atomic_load_explicit;
using std::atomic_signal_fence;
using std::atomic_store_explicit;
using std::atomic_thread_fence;
#include <cstdint>
#include <cstring>
#include <cstdlib>


// ============================================================================
// Helper: Convert memory order
// ============================================================================

namespace vj::runtime::detail {

memory_order convert_order(VjMemoryOrder order) {
    switch (order) {
        case VJ_MO_RELAXED:  return memory_order_relaxed;
        case VJ_MO_CONSUME:  return memory_order_consume;
        case VJ_MO_ACQUIRE:  return memory_order_acquire;
        case VJ_MO_RELEASE:  return memory_order_release;
        case VJ_MO_ACQ_REL:  return memory_order_acq_rel;
        default:             return memory_order_seq_cst;
    }
}


// ============================================================================
// Initialization
// ============================================================================

void atomic_bool_init_state(VjAtomicBool* a, bool value) {
    atomic_init((atomic_int*)&a->value, value ? 1 : 0);
}

void atomic_int32_init_state(VjAtomicInt32* a, int32_t value) {
    atomic_init((atomic_int_least32_t*)&a->value, value);
}

void atomic_uint32_init_state(VjAtomicUint32* a, uint32_t value) {
    atomic_init((atomic_uint_least32_t*)&a->value, value);
}

void atomic_int64_init_state(VjAtomicInt64* a, int64_t value) {
    atomic_init((atomic_int_fast64_t*)&a->value, value);
}

void atomic_uint64_init_state(VjAtomicUint64* a, uint64_t value) {
    atomic_init((atomic_uint_fast64_t*)&a->value, value);
}

void atomic_size_init_state(VjAtomicSize* a, size_t value) {
    atomic_init((atomic_size_t*)&a->value, value);
}

void atomic_ptr_init_state(VjAtomicPtr* a, void* value) {
    atomic_init((atomic_uintptr_t*)&a->value, (uintptr_t)value);
}

void atomic_flag_init_state(VjAtomicFlag* flag) {
    atomic_init((atomic_int*)&flag->flag, 0);
}

// ============================================================================
// Atomic Bool Operations
// ============================================================================

bool atomic_bool_load_state(const VjAtomicBool* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_int*)&a->value, convert_order(order)) != 0;
}

void atomic_bool_store_state(VjAtomicBool* a, bool value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_int*)&a->value, value ? 1 : 0, convert_order(order));
}

bool atomic_bool_exchange_state(VjAtomicBool* a, bool desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_int*)&a->value, desired ? 1 : 0, convert_order(order)) != 0;
}

bool atomic_bool_compare_exchange_strong_state(VjAtomicBool* a, bool* expected,
                                            bool desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    int exp = *expected ? 1 : 0;
    bool const result =
        atomic_compare_exchange_strong_explicit((atomic_int*)&a->value, &exp, desired ? 1 : 0,
                                                convert_order(success), convert_order(failure));
    *expected = exp != 0;
    return result;
}

bool atomic_bool_compare_exchange_weak_state(VjAtomicBool* a, bool* expected,
                                          bool desired, VjMemoryOrder success,
                                          VjMemoryOrder failure) {
    int exp = *expected ? 1 : 0;
    bool const result =
        atomic_compare_exchange_weak_explicit((atomic_int*)&a->value, &exp, desired ? 1 : 0,
                                              convert_order(success), convert_order(failure));
    *expected = exp != 0;
    return result;
}

// ============================================================================
// Atomic Int32 Operations
// ============================================================================

int32_t atomic_int32_load_state(const VjAtomicInt32* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_int_least32_t*)&a->value, convert_order(order));
}

void atomic_int32_store_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

int32_t atomic_int32_exchange_state(VjAtomicInt32* a, int32_t desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_int_least32_t*)&a->value, desired, convert_order(order));
}

bool atomic_int32_compare_exchange_strong_state(VjAtomicInt32* a, int32_t* expected,
                                             int32_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return atomic_compare_exchange_strong_explicit(
        (atomic_int_least32_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

bool atomic_int32_compare_exchange_weak_state(VjAtomicInt32* a, int32_t* expected,
                                           int32_t desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    return atomic_compare_exchange_weak_explicit(
        (atomic_int_least32_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

int32_t atomic_int32_fetch_add_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return atomic_fetch_add_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

int32_t atomic_int32_fetch_sub_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return atomic_fetch_sub_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

int32_t atomic_int32_fetch_and_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return atomic_fetch_and_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

int32_t atomic_int32_fetch_or_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return atomic_fetch_or_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

int32_t atomic_int32_fetch_xor_state(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return atomic_fetch_xor_explicit((atomic_int_least32_t*)&a->value, value, convert_order(order));
}

// ============================================================================
// Atomic Uint32 Operations
// ============================================================================

uint32_t atomic_uint32_load_state(const VjAtomicUint32* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_uint_least32_t*)&a->value, convert_order(order));
}

void atomic_uint32_store_state(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_uint_least32_t*)&a->value, value, convert_order(order));
}

uint32_t atomic_uint32_exchange_state(VjAtomicUint32* a, uint32_t desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_uint_least32_t*)&a->value, desired, convert_order(order));
}

bool atomic_uint32_compare_exchange_strong_state(VjAtomicUint32* a, uint32_t* expected,
                                              uint32_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return atomic_compare_exchange_strong_explicit(
        (atomic_uint_least32_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

uint32_t atomic_uint32_fetch_add_state(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return atomic_fetch_add_explicit((atomic_uint_least32_t*)&a->value, value, convert_order(order));
}

uint32_t atomic_uint32_fetch_sub_state(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return atomic_fetch_sub_explicit((atomic_uint_least32_t*)&a->value, value, convert_order(order));
}

// ============================================================================
// Atomic Int64 Operations
// ============================================================================

int64_t atomic_int64_load_state(const VjAtomicInt64* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_int_fast64_t*)&a->value, convert_order(order));
}

void atomic_int64_store_state(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_int_fast64_t*)&a->value, value, convert_order(order));
}

int64_t atomic_int64_exchange_state(VjAtomicInt64* a, int64_t desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_int_fast64_t*)&a->value, desired, convert_order(order));
}

bool atomic_int64_compare_exchange_strong_state(VjAtomicInt64* a, int64_t* expected,
                                             int64_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return atomic_compare_exchange_strong_explicit(
        (atomic_int_fast64_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

int64_t atomic_int64_fetch_add_state(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return atomic_fetch_add_explicit((atomic_int_fast64_t*)&a->value, value, convert_order(order));
}

int64_t atomic_int64_fetch_sub_state(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return atomic_fetch_sub_explicit((atomic_int_fast64_t*)&a->value, value, convert_order(order));
}

// ============================================================================
// Atomic Uint64 Operations
// ============================================================================

uint64_t atomic_uint64_load_state(const VjAtomicUint64* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_uint_fast64_t*)&a->value, convert_order(order));
}

void atomic_uint64_store_state(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_uint_fast64_t*)&a->value, value, convert_order(order));
}

uint64_t atomic_uint64_exchange_state(VjAtomicUint64* a, uint64_t desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_uint_fast64_t*)&a->value, desired, convert_order(order));
}

bool atomic_uint64_compare_exchange_strong_state(VjAtomicUint64* a, uint64_t* expected,
                                              uint64_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return atomic_compare_exchange_strong_explicit(
        (atomic_uint_fast64_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

uint64_t atomic_uint64_fetch_add_state(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return atomic_fetch_add_explicit((atomic_uint_fast64_t*)&a->value, value, convert_order(order));
}

uint64_t atomic_uint64_fetch_sub_state(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return atomic_fetch_sub_explicit((atomic_uint_fast64_t*)&a->value, value, convert_order(order));
}

// ============================================================================
// Atomic Size Operations
// ============================================================================

size_t atomic_size_load_state(const VjAtomicSize* a, VjMemoryOrder order) {
    return atomic_load_explicit((atomic_size_t*)&a->value, convert_order(order));
}

void atomic_size_store_state(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_size_t*)&a->value, value, convert_order(order));
}

size_t atomic_size_exchange_state(VjAtomicSize* a, size_t desired, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_size_t*)&a->value, desired, convert_order(order));
}

bool atomic_size_compare_exchange_strong_state(VjAtomicSize* a, size_t* expected,
                                            size_t desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    return atomic_compare_exchange_strong_explicit(
        (atomic_size_t*)&a->value, expected, desired,
        convert_order(success), convert_order(failure));
}

size_t atomic_size_fetch_add_state(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return atomic_fetch_add_explicit((atomic_size_t*)&a->value, value, convert_order(order));
}

size_t atomic_size_fetch_sub_state(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return atomic_fetch_sub_explicit((atomic_size_t*)&a->value, value, convert_order(order));
}

// ============================================================================
// Atomic Pointer Operations
// ============================================================================

void* atomic_ptr_load_state(const VjAtomicPtr* a, VjMemoryOrder order) {
    return std::bit_cast<void*>(
        atomic_load_explicit((atomic_uintptr_t*)&a->value, convert_order(order)));
}

void atomic_ptr_store_state(VjAtomicPtr* a, void* value, VjMemoryOrder order) {
    atomic_store_explicit((atomic_uintptr_t*)&a->value, std::bit_cast<uintptr_t>(value),
                          convert_order(order));
}

void* atomic_ptr_exchange_state(VjAtomicPtr* a, void* desired, VjMemoryOrder order) {
    return std::bit_cast<void*>(atomic_exchange_explicit(
        (atomic_uintptr_t*)&a->value, std::bit_cast<uintptr_t>(desired), convert_order(order)));
}

bool atomic_ptr_compare_exchange_strong_state(VjAtomicPtr* a, void** expected,
                                           void* desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    uintptr_t exp = std::bit_cast<uintptr_t>(*expected);
    bool const result = atomic_compare_exchange_strong_explicit(
        (atomic_uintptr_t*)&a->value, &exp, std::bit_cast<uintptr_t>(desired), convert_order(success),
        convert_order(failure));
    *expected = std::bit_cast<void*>(exp);
    return result;
}

bool atomic_ptr_compare_exchange_weak_state(VjAtomicPtr* a, void** expected,
                                         void* desired, VjMemoryOrder success,
                                         VjMemoryOrder failure) {
    uintptr_t exp = std::bit_cast<uintptr_t>(*expected);
    bool const result = atomic_compare_exchange_weak_explicit(
        (atomic_uintptr_t*)&a->value, &exp, std::bit_cast<uintptr_t>(desired), convert_order(success),
        convert_order(failure));
    *expected = std::bit_cast<void*>(exp);
    return result;
}

// ============================================================================
// Atomic Flag Operations
// ============================================================================

bool atomic_flag_test_and_set_state(VjAtomicFlag* flag, VjMemoryOrder order) {
    return atomic_exchange_explicit((atomic_int*)&flag->flag, 1, convert_order(order)) != 0;
}

void atomic_flag_clear_state(VjAtomicFlag* flag, VjMemoryOrder order) {
    atomic_store_explicit((atomic_int*)&flag->flag, 0, convert_order(order));
}

// ============================================================================
// Memory Fence Operations
// ============================================================================

void atomic_thread_fence_state(VjMemoryOrder order) {
    atomic_thread_fence(convert_order(order));
}

void atomic_signal_fence_state(VjMemoryOrder order) {
    atomic_signal_fence(convert_order(order));
}

// ============================================================================
// Spinlock
// ============================================================================

void spinlock_init_state(VjSpinlock* lock) {
    atomic_flag_init_state(&lock->flag);
}

void spinlock_lock_state(VjSpinlock* lock) {
    while (atomic_flag_test_and_set_state(&lock->flag, VJ_MO_ACQUIRE)) {
        // Spin with exponential backoff
        for (int i = 0; i < 100; i++) {
            // Busy wait
        }
    }
}

bool spinlock_trylock_state(VjSpinlock* lock) {
    return !atomic_flag_test_and_set_state(&lock->flag, VJ_MO_ACQUIRE);
}

void spinlock_unlock_state(VjSpinlock* lock) {
    atomic_flag_clear_state(&lock->flag, VJ_MO_RELEASE);
}

// ============================================================================
// Ticket Lock
// ============================================================================

void ticket_lock_init_state(VjTicketLock* lock) {
    atomic_uint32_init_state(&lock->ticket, 0);
    atomic_uint32_init_state(&lock->serving, 0);
}

void ticket_lock_lock_state(VjTicketLock* lock) {
    uint32_t const my_ticket = atomic_uint32_fetch_add_state(&lock->ticket, 1, VJ_MO_ACQ_REL);
    while (atomic_uint32_load_state(&lock->serving, VJ_MO_ACQUIRE) != my_ticket) {
        // Spin wait
        for (int i = 0; i < 100; i++) {
            // Busy wait
        }
    }
}

bool ticket_lock_trylock_state(VjTicketLock* lock) {
    uint32_t const serving = atomic_uint32_load_state(&lock->serving, VJ_MO_RELAXED);
    uint32_t const ticket = atomic_uint32_load_state(&lock->ticket, VJ_MO_RELAXED);

    if (serving == ticket) {
        uint32_t expected = ticket;
        return atomic_uint32_compare_exchange_strong_state(&lock->ticket, &expected, ticket + 1,
                                                        VJ_MO_ACQ_REL, VJ_MO_RELAXED);
    }
    return false;
}

void ticket_lock_unlock_state(VjTicketLock* lock) {
    atomic_uint32_fetch_add_state(&lock->serving, 1, VJ_MO_RELEASE);
}

// ============================================================================
// Read-Write Spinlock
// ============================================================================

#define RW_WRITER_BIT 0x80000000

void rw_spinlock_init_state(VjRWSpinlock* lock) {
    atomic_int32_init_state(&lock->state, 0);
}

void rw_spinlock_read_lock_state(VjRWSpinlock* lock) {
    while (true) {
        int32_t const state = atomic_int32_load_state(&lock->state, VJ_MO_RELAXED);
        if (state >= 0) {
            int32_t expected = state;
            if (atomic_int32_compare_exchange_weak_state(&lock->state, &expected, state + 1,
                                                      VJ_MO_ACQUIRE, VJ_MO_RELAXED)) {
                return;
            }
        }
        // Spin
        for (int i = 0; i < 100; i++) {
            // Busy wait
        }
    }
}

bool rw_spinlock_try_read_lock_state(VjRWSpinlock* lock) {
    int32_t const state = atomic_int32_load_state(&lock->state, VJ_MO_RELAXED);
    if (state >= 0) {
        int32_t expected = state;
        return atomic_int32_compare_exchange_strong_state(&lock->state, &expected, state + 1,
                                                       VJ_MO_ACQUIRE, VJ_MO_RELAXED);
    }
    return false;
}

void rw_spinlock_read_unlock_state(VjRWSpinlock* lock) {
    atomic_int32_fetch_sub_state(&lock->state, 1, VJ_MO_RELEASE);
}

void rw_spinlock_write_lock_state(VjRWSpinlock* lock) {
    while (true) {
        int32_t expected = 0;
        if (atomic_int32_compare_exchange_weak_state(&lock->state, &expected, -1,
                                                  VJ_MO_ACQUIRE, VJ_MO_RELAXED)) {
            return;
        }
        // Spin
        for (int i = 0; i < 100; i++) {
            // Busy wait
        }
    }
}

bool rw_spinlock_try_write_lock_state(VjRWSpinlock* lock) {
    int32_t expected = 0;
    return atomic_int32_compare_exchange_strong_state(&lock->state, &expected, -1,
                                                   VJ_MO_ACQUIRE, VJ_MO_RELAXED);
}

void rw_spinlock_write_unlock_state(VjRWSpinlock* lock) {
    atomic_int32_store_state(&lock->state, 0, VJ_MO_RELEASE);
}

// ============================================================================
// Sequence Lock
// ============================================================================

void seqlock_init_state(VjSeqLock* lock) {
    atomic_uint32_init_state(&lock->sequence, 0);
}

void seqlock_write_lock_state(VjSeqLock* lock) {
    // Increment to odd (writer active)
    atomic_uint32_fetch_add_state(&lock->sequence, 1, VJ_MO_ACQ_REL);
    atomic_thread_fence_state(VJ_MO_RELEASE);
}

void seqlock_write_unlock_state(VjSeqLock* lock) {
    atomic_thread_fence_state(VJ_MO_RELEASE);
    // Increment to even (stable)
    atomic_uint32_fetch_add_state(&lock->sequence, 1, VJ_MO_RELEASE);
}

uint32_t seqlock_read_begin_state(const VjSeqLock* lock) {
    uint32_t seq;
    do {
        seq = atomic_uint32_load_state(&lock->sequence, VJ_MO_ACQUIRE);
    } while (seq & 1);  // Wait if writer is active
    return seq;
}

bool seqlock_read_validate_state(const VjSeqLock* lock, uint32_t start_seq) {
    atomic_thread_fence_state(VJ_MO_ACQUIRE);
    return atomic_uint32_load_state(&lock->sequence, VJ_MO_RELAXED) == start_seq;
}

// ============================================================================
// Hazard Pointer
// ============================================================================

void hazard_domain_init_state(VjHazardDomain* domain) {
    domain->head = nullptr;
    atomic_size_init_state(&domain->count, 0);
    spinlock_init_state(&domain->lock);
}

void hazard_domain_destroy_state(VjHazardDomain* domain) {
    VjHazardPointer* hp = domain->head;
    while (hp) {
        VjHazardPointer* next = hp->next;
        vj_heap_free(hp);
        hp = next;
    }
    domain->head = nullptr;
}

VjHazardPointer* hazard_acquire_state(VjHazardDomain* domain) {
    // Try to find a free slot
    VjHazardPointer* hp = domain->head;
    while (hp) {
        void const* ptr = atomic_ptr_load_state(&hp->ptr, VJ_MO_RELAXED);
        if (ptr == nullptr) {
            void* expected = nullptr;
            if (atomic_ptr_compare_exchange_strong_state(&hp->ptr, &expected, (void*)1,
                                                      VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
                return hp;
            }
        }
        hp = hp->next;
    }
    
    // Allocate new slot
    hp = static_cast<VjHazardPointer*>(vj_heap_alloc(sizeof(VjHazardPointer)));
    if (!hp) return nullptr;
    
    atomic_ptr_init_state(&hp->ptr, (void*)1);
    
    spinlock_lock_state(&domain->lock);
    hp->next = domain->head;
    domain->head = hp;
    atomic_size_fetch_add_state(&domain->count, 1, VJ_MO_RELAXED);
    spinlock_unlock_state(&domain->lock);
    
    return hp;
}

void hazard_release_state(VjHazardDomain* domain, VjHazardPointer* hp) {
    (void)domain;
    atomic_ptr_store_state(&hp->ptr, nullptr, VJ_MO_RELEASE);
}

void hazard_protect_state(VjHazardPointer* hp, void* ptr) {
    atomic_ptr_store_state(&hp->ptr, ptr, VJ_MO_RELEASE);
}

void hazard_clear_state(VjHazardPointer* hp) {
    // Mark as reserved but not protecting anything
    atomic_ptr_store_state(&hp->ptr, (void*)1, VJ_MO_RELEASE);
}

bool hazard_is_protected_state(VjHazardDomain* domain, void* ptr) {
    VjHazardPointer const* hp = domain->head;
    while (hp) {
        void const* protected_ptr = atomic_ptr_load_state(&hp->ptr, VJ_MO_ACQUIRE);
        if (protected_ptr == ptr) {
            return true;
        }
        hp = hp->next;
    }
    return false;
}

// ============================================================================
// Epoch-Based Reclamation
// ============================================================================

void epoch_domain_init_state(VjEpochDomain* domain) {
    atomic_uint64_init_state(&domain->global_epoch, 0);
    for (int i = 0; i < VJ_MAX_HAZARD_THREADS; i++) {
        atomic_uint64_init_state(&domain->thread_epochs[i], 0);
        atomic_bool_init_state(&domain->active[i], false);
    }
}

int epoch_register_state(VjEpochDomain* domain) {
    for (int i = 0; i < VJ_MAX_HAZARD_THREADS; i++) {
        bool expected = false;
        if (atomic_bool_compare_exchange_strong_state(&domain->active[i], &expected, true,
                                                   VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            return i;
        }
    }
    return -1;  // No free slots
}

void epoch_unregister_state(VjEpochDomain* domain, int thread_id) {
    if (thread_id >= 0 && thread_id < VJ_MAX_HAZARD_THREADS) {
        atomic_bool_store_state(&domain->active[thread_id], false, VJ_MO_RELEASE);
    }
}

void epoch_enter_state(VjEpochDomain* domain, int thread_id) {
    if (thread_id >= 0 && thread_id < VJ_MAX_HAZARD_THREADS) {
        uint64_t const global = atomic_uint64_load_state(&domain->global_epoch, VJ_MO_ACQUIRE);
        atomic_uint64_store_state(&domain->thread_epochs[thread_id], global, VJ_MO_RELEASE);
        atomic_thread_fence_state(VJ_MO_SEQ_CST);
    }
}

void epoch_exit_state(VjEpochDomain* domain, int thread_id) {
    if (thread_id >= 0 && thread_id < VJ_MAX_HAZARD_THREADS) {
        // Set to max value to indicate not in critical section
        atomic_uint64_store_state(&domain->thread_epochs[thread_id], UINT64_MAX, VJ_MO_RELEASE);
    }
}

bool epoch_try_advance_state(VjEpochDomain* domain) {
    uint64_t const global = atomic_uint64_load_state(&domain->global_epoch, VJ_MO_ACQUIRE);

    // Check if all threads have caught up
    for (int i = 0; i < VJ_MAX_HAZARD_THREADS; i++) {
        if (atomic_bool_load_state(&domain->active[i], VJ_MO_ACQUIRE)) {
            uint64_t const thread_epoch =
                atomic_uint64_load_state(&domain->thread_epochs[i], VJ_MO_ACQUIRE);
            if (thread_epoch != UINT64_MAX && thread_epoch < global) {
                return false;  // Thread hasn't caught up
            }
        }
    }
    
    // Advance global epoch
    uint64_t expected = global;
    return atomic_uint64_compare_exchange_strong_state(&domain->global_epoch, &expected, global + 1,
                                                    VJ_MO_ACQ_REL, VJ_MO_RELAXED);
}

uint64_t epoch_current_state(const VjEpochDomain* domain) {
    return atomic_uint64_load_state(&domain->global_epoch, VJ_MO_ACQUIRE);
}

bool epoch_is_safe_state(VjEpochDomain* domain, uint64_t epoch) {
    uint64_t const current = epoch_current_state(domain);

    // Safe if at least 2 epochs have passed
    if (current < epoch + 2) {
        return false;
    }
    
    // Check that no thread is in the old epoch
    for (int i = 0; i < VJ_MAX_HAZARD_THREADS; i++) {
        if (atomic_bool_load_state(&domain->active[i], VJ_MO_ACQUIRE)) {
            uint64_t const thread_epoch =
                atomic_uint64_load_state(&domain->thread_epochs[i], VJ_MO_ACQUIRE);
            if (thread_epoch != UINT64_MAX && thread_epoch <= epoch) {
                return false;
            }
        }
    }
    
    return true;
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
void atomic_bool_init_impl(VjAtomicBool* a, bool value) {
    detail::atomic_bool_init_state(a, value);
}

void atomic_int32_init_impl(VjAtomicInt32* a, int32_t value) {
    detail::atomic_int32_init_state(a, value);
}

void atomic_uint32_init_impl(VjAtomicUint32* a, uint32_t value) {
    detail::atomic_uint32_init_state(a, value);
}

void atomic_int64_init_impl(VjAtomicInt64* a, int64_t value) {
    detail::atomic_int64_init_state(a, value);
}

void atomic_uint64_init_impl(VjAtomicUint64* a, uint64_t value) {
    detail::atomic_uint64_init_state(a, value);
}

void atomic_size_init_impl(VjAtomicSize* a, size_t value) {
    detail::atomic_size_init_state(a, value);
}

void atomic_ptr_init_impl(VjAtomicPtr* a, void* value) {
    detail::atomic_ptr_init_state(a, value);
}

void atomic_flag_init_impl(VjAtomicFlag* flag) {
    detail::atomic_flag_init_state(flag);
}

bool atomic_bool_load_impl(const VjAtomicBool* a, VjMemoryOrder order) {
    return detail::atomic_bool_load_state(a, order);
}

void atomic_bool_store_impl(VjAtomicBool* a, bool value, VjMemoryOrder order) {
    detail::atomic_bool_store_state(a, value, order);
}

bool atomic_bool_exchange_impl(VjAtomicBool* a, bool desired, VjMemoryOrder order) {
    return detail::atomic_bool_exchange_state(a, desired, order);
}

bool atomic_bool_compare_exchange_strong_impl(VjAtomicBool* a, bool* expected,
                                            bool desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    return detail::atomic_bool_compare_exchange_strong_state(a, expected, desired, success, failure);
}

bool atomic_bool_compare_exchange_weak_impl(VjAtomicBool* a, bool* expected,
                                          bool desired, VjMemoryOrder success,
                                          VjMemoryOrder failure) {
    return detail::atomic_bool_compare_exchange_weak_state(a, expected, desired, success, failure);
}

int32_t atomic_int32_load_impl(const VjAtomicInt32* a, VjMemoryOrder order) {
    return detail::atomic_int32_load_state(a, order);
}

void atomic_int32_store_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    detail::atomic_int32_store_state(a, value, order);
}

int32_t atomic_int32_exchange_impl(VjAtomicInt32* a, int32_t desired, VjMemoryOrder order) {
    return detail::atomic_int32_exchange_state(a, desired, order);
}

bool atomic_int32_compare_exchange_strong_impl(VjAtomicInt32* a, int32_t* expected,
                                             int32_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return detail::atomic_int32_compare_exchange_strong_state(a, expected, desired, success, failure);
}

bool atomic_int32_compare_exchange_weak_impl(VjAtomicInt32* a, int32_t* expected,
                                           int32_t desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    return detail::atomic_int32_compare_exchange_weak_state(a, expected, desired, success, failure);
}

int32_t atomic_int32_fetch_add_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return detail::atomic_int32_fetch_add_state(a, value, order);
}

int32_t atomic_int32_fetch_sub_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return detail::atomic_int32_fetch_sub_state(a, value, order);
}

int32_t atomic_int32_fetch_and_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return detail::atomic_int32_fetch_and_state(a, value, order);
}

int32_t atomic_int32_fetch_or_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return detail::atomic_int32_fetch_or_state(a, value, order);
}

int32_t atomic_int32_fetch_xor_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return detail::atomic_int32_fetch_xor_state(a, value, order);
}

uint32_t atomic_uint32_load_impl(const VjAtomicUint32* a, VjMemoryOrder order) {
    return detail::atomic_uint32_load_state(a, order);
}

void atomic_uint32_store_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    detail::atomic_uint32_store_state(a, value, order);
}

uint32_t atomic_uint32_exchange_impl(VjAtomicUint32* a, uint32_t desired, VjMemoryOrder order) {
    return detail::atomic_uint32_exchange_state(a, desired, order);
}

bool atomic_uint32_compare_exchange_strong_impl(VjAtomicUint32* a, uint32_t* expected,
                                              uint32_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return detail::atomic_uint32_compare_exchange_strong_state(a, expected, desired, success, failure);
}

uint32_t atomic_uint32_fetch_add_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return detail::atomic_uint32_fetch_add_state(a, value, order);
}

uint32_t atomic_uint32_fetch_sub_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return detail::atomic_uint32_fetch_sub_state(a, value, order);
}

int64_t atomic_int64_load_impl(const VjAtomicInt64* a, VjMemoryOrder order) {
    return detail::atomic_int64_load_state(a, order);
}

void atomic_int64_store_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    detail::atomic_int64_store_state(a, value, order);
}

int64_t atomic_int64_exchange_impl(VjAtomicInt64* a, int64_t desired, VjMemoryOrder order) {
    return detail::atomic_int64_exchange_state(a, desired, order);
}

bool atomic_int64_compare_exchange_strong_impl(VjAtomicInt64* a, int64_t* expected,
                                             int64_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return detail::atomic_int64_compare_exchange_strong_state(a, expected, desired, success, failure);
}

int64_t atomic_int64_fetch_add_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return detail::atomic_int64_fetch_add_state(a, value, order);
}

int64_t atomic_int64_fetch_sub_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return detail::atomic_int64_fetch_sub_state(a, value, order);
}

uint64_t atomic_uint64_load_impl(const VjAtomicUint64* a, VjMemoryOrder order) {
    return detail::atomic_uint64_load_state(a, order);
}

void atomic_uint64_store_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    detail::atomic_uint64_store_state(a, value, order);
}

uint64_t atomic_uint64_exchange_impl(VjAtomicUint64* a, uint64_t desired, VjMemoryOrder order) {
    return detail::atomic_uint64_exchange_state(a, desired, order);
}

bool atomic_uint64_compare_exchange_strong_impl(VjAtomicUint64* a, uint64_t* expected,
                                              uint64_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return detail::atomic_uint64_compare_exchange_strong_state(a, expected, desired, success, failure);
}

uint64_t atomic_uint64_fetch_add_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return detail::atomic_uint64_fetch_add_state(a, value, order);
}

uint64_t atomic_uint64_fetch_sub_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return detail::atomic_uint64_fetch_sub_state(a, value, order);
}

size_t atomic_size_load_impl(const VjAtomicSize* a, VjMemoryOrder order) {
    return detail::atomic_size_load_state(a, order);
}

void atomic_size_store_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    detail::atomic_size_store_state(a, value, order);
}

size_t atomic_size_exchange_impl(VjAtomicSize* a, size_t desired, VjMemoryOrder order) {
    return detail::atomic_size_exchange_state(a, desired, order);
}

bool atomic_size_compare_exchange_strong_impl(VjAtomicSize* a, size_t* expected,
                                            size_t desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    return detail::atomic_size_compare_exchange_strong_state(a, expected, desired, success, failure);
}

size_t atomic_size_fetch_add_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return detail::atomic_size_fetch_add_state(a, value, order);
}

size_t atomic_size_fetch_sub_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return detail::atomic_size_fetch_sub_state(a, value, order);
}

void* atomic_ptr_load_impl(const VjAtomicPtr* a, VjMemoryOrder order) {
    return detail::atomic_ptr_load_state(a, order);
}

void atomic_ptr_store_impl(VjAtomicPtr* a, void* value, VjMemoryOrder order) {
    detail::atomic_ptr_store_state(a, value, order);
}

void* atomic_ptr_exchange_impl(VjAtomicPtr* a, void* desired, VjMemoryOrder order) {
    return detail::atomic_ptr_exchange_state(a, desired, order);
}

bool atomic_ptr_compare_exchange_strong_impl(VjAtomicPtr* a, void** expected,
                                           void* desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    return detail::atomic_ptr_compare_exchange_strong_state(a, expected, desired, success, failure);
}

bool atomic_ptr_compare_exchange_weak_impl(VjAtomicPtr* a, void** expected,
                                         void* desired, VjMemoryOrder success,
                                         VjMemoryOrder failure) {
    return detail::atomic_ptr_compare_exchange_weak_state(a, expected, desired, success, failure);
}

bool atomic_flag_test_and_set_impl(VjAtomicFlag* flag, VjMemoryOrder order) {
    return detail::atomic_flag_test_and_set_state(flag, order);
}

void atomic_flag_clear_impl(VjAtomicFlag* flag, VjMemoryOrder order) {
    detail::atomic_flag_clear_state(flag, order);
}

void atomic_thread_fence_impl(VjMemoryOrder order) {
    detail::atomic_thread_fence_state(order);
}

void atomic_signal_fence_impl(VjMemoryOrder order) {
    detail::atomic_signal_fence_state(order);
}

void spinlock_init_impl(VjSpinlock* lock) {
    detail::spinlock_init_state(lock);
}

void spinlock_lock_impl(VjSpinlock* lock) {
    detail::spinlock_lock_state(lock);
}

bool spinlock_trylock_impl(VjSpinlock* lock) {
    return detail::spinlock_trylock_state(lock);
}

void spinlock_unlock_impl(VjSpinlock* lock) {
    detail::spinlock_unlock_state(lock);
}

void ticket_lock_init_impl(VjTicketLock* lock) {
    detail::ticket_lock_init_state(lock);
}

void ticket_lock_lock_impl(VjTicketLock* lock) {
    detail::ticket_lock_lock_state(lock);
}

bool ticket_lock_trylock_impl(VjTicketLock* lock) {
    return detail::ticket_lock_trylock_state(lock);
}

void ticket_lock_unlock_impl(VjTicketLock* lock) {
    detail::ticket_lock_unlock_state(lock);
}

void rw_spinlock_init_impl(VjRWSpinlock* lock) {
    detail::rw_spinlock_init_state(lock);
}

void rw_spinlock_read_lock_impl(VjRWSpinlock* lock) {
    detail::rw_spinlock_read_lock_state(lock);
}

bool rw_spinlock_try_read_lock_impl(VjRWSpinlock* lock) {
    return detail::rw_spinlock_try_read_lock_state(lock);
}

void rw_spinlock_read_unlock_impl(VjRWSpinlock* lock) {
    detail::rw_spinlock_read_unlock_state(lock);
}

void rw_spinlock_write_lock_impl(VjRWSpinlock* lock) {
    detail::rw_spinlock_write_lock_state(lock);
}

bool rw_spinlock_try_write_lock_impl(VjRWSpinlock* lock) {
    return detail::rw_spinlock_try_write_lock_state(lock);
}

void rw_spinlock_write_unlock_impl(VjRWSpinlock* lock) {
    detail::rw_spinlock_write_unlock_state(lock);
}

void seqlock_init_impl(VjSeqLock* lock) {
    detail::seqlock_init_state(lock);
}

void seqlock_write_lock_impl(VjSeqLock* lock) {
    detail::seqlock_write_lock_state(lock);
}

void seqlock_write_unlock_impl(VjSeqLock* lock) {
    detail::seqlock_write_unlock_state(lock);
}

uint32_t seqlock_read_begin_impl(const VjSeqLock* lock) {
    return detail::seqlock_read_begin_state(lock);
}

bool seqlock_read_validate_impl(const VjSeqLock* lock, uint32_t start_seq) {
    return detail::seqlock_read_validate_state(lock, start_seq);
}

void hazard_domain_init_impl(VjHazardDomain* domain) {
    detail::hazard_domain_init_state(domain);
}

void hazard_domain_destroy_impl(VjHazardDomain* domain) {
    detail::hazard_domain_destroy_state(domain);
}

VjHazardPointer* hazard_acquire_impl(VjHazardDomain* domain) {
    return detail::hazard_acquire_state(domain);
}

void hazard_release_impl(VjHazardDomain* domain, VjHazardPointer* hp) {
    detail::hazard_release_state(domain, hp);
}

void hazard_protect_impl(VjHazardPointer* hp, void* ptr) {
    detail::hazard_protect_state(hp, ptr);
}

void hazard_clear_impl(VjHazardPointer* hp) {
    detail::hazard_clear_state(hp);
}

bool hazard_is_protected_impl(VjHazardDomain* domain, void* ptr) {
    return detail::hazard_is_protected_state(domain, ptr);
}

void epoch_domain_init_impl(VjEpochDomain* domain) {
    detail::epoch_domain_init_state(domain);
}

int epoch_register_impl(VjEpochDomain* domain) {
    return detail::epoch_register_state(domain);
}

void epoch_unregister_impl(VjEpochDomain* domain, int thread_id) {
    detail::epoch_unregister_state(domain, thread_id);
}

void epoch_enter_impl(VjEpochDomain* domain, int thread_id) {
    detail::epoch_enter_state(domain, thread_id);
}

void epoch_exit_impl(VjEpochDomain* domain, int thread_id) {
    detail::epoch_exit_state(domain, thread_id);
}

bool epoch_try_advance_impl(VjEpochDomain* domain) {
    return detail::epoch_try_advance_state(domain);
}

uint64_t epoch_current_impl(const VjEpochDomain* domain) {
    return detail::epoch_current_state(domain);
}

bool epoch_is_safe_impl(VjEpochDomain* domain, uint64_t epoch) {
    return detail::epoch_is_safe_state(domain, epoch);
}

}  // namespace vj::runtime
