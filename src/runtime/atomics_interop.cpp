/**
 * @file atomics_interop.cpp
 * @brief C ABI bridge for atomic operations.
 */
#include "vj/runtime/atomics_impl.hpp"

#include "vj/atomics.hpp"

void vj_atomic_bool_init(VjAtomicBool* a, bool value) {
    vj::runtime::atomic_bool_init_impl(a, value);
}

void vj_atomic_int32_init(VjAtomicInt32* a, int32_t value) {
    vj::runtime::atomic_int32_init_impl(a, value);
}

void vj_atomic_uint32_init(VjAtomicUint32* a, uint32_t value) {
    vj::runtime::atomic_uint32_init_impl(a, value);
}

void vj_atomic_int64_init(VjAtomicInt64* a, int64_t value) {
    vj::runtime::atomic_int64_init_impl(a, value);
}

void vj_atomic_uint64_init(VjAtomicUint64* a, uint64_t value) {
    vj::runtime::atomic_uint64_init_impl(a, value);
}

void vj_atomic_size_init(VjAtomicSize* a, size_t value) {
    vj::runtime::atomic_size_init_impl(a, value);
}

void vj_atomic_ptr_init(VjAtomicPtr* a, void* value) {
    vj::runtime::atomic_ptr_init_impl(a, value);
}

void vj_atomic_flag_init(VjAtomicFlag* flag) {
    vj::runtime::atomic_flag_init_impl(flag);
}

bool vj_atomic_bool_load(const VjAtomicBool* a, VjMemoryOrder order) {
    return vj::runtime::atomic_bool_load_impl(a, order);
}

void vj_atomic_bool_store(VjAtomicBool* a, bool value, VjMemoryOrder order) {
    vj::runtime::atomic_bool_store_impl(a, value, order);
}

bool vj_atomic_bool_exchange(VjAtomicBool* a, bool desired, VjMemoryOrder order) {
    return vj::runtime::atomic_bool_exchange_impl(a, desired, order);
}

bool vj_atomic_bool_compare_exchange_strong(VjAtomicBool* a, bool* expected,
                                            bool desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    return vj::runtime::atomic_bool_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

bool vj_atomic_bool_compare_exchange_weak(VjAtomicBool* a, bool* expected,
                                          bool desired, VjMemoryOrder success,
                                          VjMemoryOrder failure) {
    return vj::runtime::atomic_bool_compare_exchange_weak_impl(a, expected, desired, success, failure);
}

int32_t vj_atomic_int32_load(const VjAtomicInt32* a, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_load_impl(a, order);
}

void vj_atomic_int32_store(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    vj::runtime::atomic_int32_store_impl(a, value, order);
}

int32_t vj_atomic_int32_exchange(VjAtomicInt32* a, int32_t desired, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_exchange_impl(a, desired, order);
}

bool vj_atomic_int32_compare_exchange_strong(VjAtomicInt32* a, int32_t* expected,
                                             int32_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return vj::runtime::atomic_int32_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

bool vj_atomic_int32_compare_exchange_weak(VjAtomicInt32* a, int32_t* expected,
                                           int32_t desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    return vj::runtime::atomic_int32_compare_exchange_weak_impl(a, expected, desired, success, failure);
}

int32_t vj_atomic_int32_fetch_add(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_fetch_add_impl(a, value, order);
}

int32_t vj_atomic_int32_fetch_sub(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_fetch_sub_impl(a, value, order);
}

int32_t vj_atomic_int32_fetch_and(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_fetch_and_impl(a, value, order);
}

int32_t vj_atomic_int32_fetch_or(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_fetch_or_impl(a, value, order);
}

int32_t vj_atomic_int32_fetch_xor(VjAtomicInt32* a, int32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int32_fetch_xor_impl(a, value, order);
}

uint32_t vj_atomic_uint32_load(const VjAtomicUint32* a, VjMemoryOrder order) {
    return vj::runtime::atomic_uint32_load_impl(a, order);
}

void vj_atomic_uint32_store(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    vj::runtime::atomic_uint32_store_impl(a, value, order);
}

uint32_t vj_atomic_uint32_exchange(VjAtomicUint32* a, uint32_t desired, VjMemoryOrder order) {
    return vj::runtime::atomic_uint32_exchange_impl(a, desired, order);
}

bool vj_atomic_uint32_compare_exchange_strong(VjAtomicUint32* a, uint32_t* expected,
                                              uint32_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return vj::runtime::atomic_uint32_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

uint32_t vj_atomic_uint32_fetch_add(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_uint32_fetch_add_impl(a, value, order);
}

uint32_t vj_atomic_uint32_fetch_sub(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_uint32_fetch_sub_impl(a, value, order);
}

int64_t vj_atomic_int64_load(const VjAtomicInt64* a, VjMemoryOrder order) {
    return vj::runtime::atomic_int64_load_impl(a, order);
}

void vj_atomic_int64_store(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    vj::runtime::atomic_int64_store_impl(a, value, order);
}

int64_t vj_atomic_int64_exchange(VjAtomicInt64* a, int64_t desired, VjMemoryOrder order) {
    return vj::runtime::atomic_int64_exchange_impl(a, desired, order);
}

bool vj_atomic_int64_compare_exchange_strong(VjAtomicInt64* a, int64_t* expected,
                                             int64_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure) {
    return vj::runtime::atomic_int64_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

int64_t vj_atomic_int64_fetch_add(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int64_fetch_add_impl(a, value, order);
}

int64_t vj_atomic_int64_fetch_sub(VjAtomicInt64* a, int64_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_int64_fetch_sub_impl(a, value, order);
}

uint64_t vj_atomic_uint64_load(const VjAtomicUint64* a, VjMemoryOrder order) {
    return vj::runtime::atomic_uint64_load_impl(a, order);
}

void vj_atomic_uint64_store(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    vj::runtime::atomic_uint64_store_impl(a, value, order);
}

uint64_t vj_atomic_uint64_exchange(VjAtomicUint64* a, uint64_t desired, VjMemoryOrder order) {
    return vj::runtime::atomic_uint64_exchange_impl(a, desired, order);
}

bool vj_atomic_uint64_compare_exchange_strong(VjAtomicUint64* a, uint64_t* expected,
                                              uint64_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure) {
    return vj::runtime::atomic_uint64_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

uint64_t vj_atomic_uint64_fetch_add(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_uint64_fetch_add_impl(a, value, order);
}

uint64_t vj_atomic_uint64_fetch_sub(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_uint64_fetch_sub_impl(a, value, order);
}

size_t vj_atomic_size_load(const VjAtomicSize* a, VjMemoryOrder order) {
    return vj::runtime::atomic_size_load_impl(a, order);
}

void vj_atomic_size_store(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    vj::runtime::atomic_size_store_impl(a, value, order);
}

size_t vj_atomic_size_exchange(VjAtomicSize* a, size_t desired, VjMemoryOrder order) {
    return vj::runtime::atomic_size_exchange_impl(a, desired, order);
}

bool vj_atomic_size_compare_exchange_strong(VjAtomicSize* a, size_t* expected,
                                            size_t desired, VjMemoryOrder success,
                                            VjMemoryOrder failure) {
    return vj::runtime::atomic_size_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

size_t vj_atomic_size_fetch_add(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_size_fetch_add_impl(a, value, order);
}

size_t vj_atomic_size_fetch_sub(VjAtomicSize* a, size_t value, VjMemoryOrder order) {
    return vj::runtime::atomic_size_fetch_sub_impl(a, value, order);
}

void* vj_atomic_ptr_load(const VjAtomicPtr* a, VjMemoryOrder order) {
    return vj::runtime::atomic_ptr_load_impl(a, order);
}

void vj_atomic_ptr_store(VjAtomicPtr* a, void* value, VjMemoryOrder order) {
    vj::runtime::atomic_ptr_store_impl(a, value, order);
}

void* vj_atomic_ptr_exchange(VjAtomicPtr* a, void* desired, VjMemoryOrder order) {
    return vj::runtime::atomic_ptr_exchange_impl(a, desired, order);
}

bool vj_atomic_ptr_compare_exchange_strong(VjAtomicPtr* a, void** expected,
                                           void* desired, VjMemoryOrder success,
                                           VjMemoryOrder failure) {
    return vj::runtime::atomic_ptr_compare_exchange_strong_impl(a, expected, desired, success, failure);
}

bool vj_atomic_ptr_compare_exchange_weak(VjAtomicPtr* a, void** expected,
                                         void* desired, VjMemoryOrder success,
                                         VjMemoryOrder failure) {
    return vj::runtime::atomic_ptr_compare_exchange_weak_impl(a, expected, desired, success, failure);
}

bool vj_atomic_flag_test_and_set(VjAtomicFlag* flag, VjMemoryOrder order) {
    return vj::runtime::atomic_flag_test_and_set_impl(flag, order);
}

void vj_atomic_flag_clear(VjAtomicFlag* flag, VjMemoryOrder order) {
    vj::runtime::atomic_flag_clear_impl(flag, order);
}

void vj_atomic_thread_fence(VjMemoryOrder order) {
    vj::runtime::atomic_thread_fence_impl(order);
}

void vj_atomic_signal_fence(VjMemoryOrder order) {
    vj::runtime::atomic_signal_fence_impl(order);
}

void vj_spinlock_init(VjSpinlock* lock) {
    vj::runtime::spinlock_init_impl(lock);
}

void vj_spinlock_lock(VjSpinlock* lock) {
    vj::runtime::spinlock_lock_impl(lock);
}

bool vj_spinlock_trylock(VjSpinlock* lock) {
    return vj::runtime::spinlock_trylock_impl(lock);
}

void vj_spinlock_unlock(VjSpinlock* lock) {
    vj::runtime::spinlock_unlock_impl(lock);
}

void vj_ticket_lock_init(VjTicketLock* lock) {
    vj::runtime::ticket_lock_init_impl(lock);
}

void vj_ticket_lock_lock(VjTicketLock* lock) {
    vj::runtime::ticket_lock_lock_impl(lock);
}

bool vj_ticket_lock_trylock(VjTicketLock* lock) {
    return vj::runtime::ticket_lock_trylock_impl(lock);
}

void vj_ticket_lock_unlock(VjTicketLock* lock) {
    vj::runtime::ticket_lock_unlock_impl(lock);
}

void vj_rw_spinlock_init(VjRWSpinlock* lock) {
    vj::runtime::rw_spinlock_init_impl(lock);
}

void vj_rw_spinlock_read_lock(VjRWSpinlock* lock) {
    vj::runtime::rw_spinlock_read_lock_impl(lock);
}

bool vj_rw_spinlock_try_read_lock(VjRWSpinlock* lock) {
    return vj::runtime::rw_spinlock_try_read_lock_impl(lock);
}

void vj_rw_spinlock_read_unlock(VjRWSpinlock* lock) {
    vj::runtime::rw_spinlock_read_unlock_impl(lock);
}

void vj_rw_spinlock_write_lock(VjRWSpinlock* lock) {
    vj::runtime::rw_spinlock_write_lock_impl(lock);
}

bool vj_rw_spinlock_try_write_lock(VjRWSpinlock* lock) {
    return vj::runtime::rw_spinlock_try_write_lock_impl(lock);
}

void vj_rw_spinlock_write_unlock(VjRWSpinlock* lock) {
    vj::runtime::rw_spinlock_write_unlock_impl(lock);
}

void vj_seqlock_init(VjSeqLock* lock) {
    vj::runtime::seqlock_init_impl(lock);
}

void vj_seqlock_write_lock(VjSeqLock* lock) {
    vj::runtime::seqlock_write_lock_impl(lock);
}

void vj_seqlock_write_unlock(VjSeqLock* lock) {
    vj::runtime::seqlock_write_unlock_impl(lock);
}

uint32_t vj_seqlock_read_begin(const VjSeqLock* lock) {
    return vj::runtime::seqlock_read_begin_impl(lock);
}

bool vj_seqlock_read_validate(const VjSeqLock* lock, uint32_t start_seq) {
    return vj::runtime::seqlock_read_validate_impl(lock, start_seq);
}

void vj_hazard_domain_init(VjHazardDomain* domain) {
    vj::runtime::hazard_domain_init_impl(domain);
}

void vj_hazard_domain_destroy(VjHazardDomain* domain) {
    vj::runtime::hazard_domain_destroy_impl(domain);
}

VjHazardPointer* vj_hazard_acquire(VjHazardDomain* domain) {
    return vj::runtime::hazard_acquire_impl(domain);
}

void vj_hazard_release(VjHazardDomain* domain, VjHazardPointer* hp) {
    vj::runtime::hazard_release_impl(domain, hp);
}

void vj_hazard_protect(VjHazardPointer* hp, void* ptr) {
    vj::runtime::hazard_protect_impl(hp, ptr);
}

void vj_hazard_clear(VjHazardPointer* hp) {
    vj::runtime::hazard_clear_impl(hp);
}

bool vj_hazard_is_protected(VjHazardDomain* domain, void* ptr) {
    return vj::runtime::hazard_is_protected_impl(domain, ptr);
}

void vj_epoch_domain_init(VjEpochDomain* domain) {
    vj::runtime::epoch_domain_init_impl(domain);
}

int vj_epoch_register(VjEpochDomain* domain) {
    return vj::runtime::epoch_register_impl(domain);
}

void vj_epoch_unregister(VjEpochDomain* domain, int thread_id) {
    vj::runtime::epoch_unregister_impl(domain, thread_id);
}

void vj_epoch_enter(VjEpochDomain* domain, int thread_id) {
    vj::runtime::epoch_enter_impl(domain, thread_id);
}

void vj_epoch_exit(VjEpochDomain* domain, int thread_id) {
    vj::runtime::epoch_exit_impl(domain, thread_id);
}

bool vj_epoch_try_advance(VjEpochDomain* domain) {
    return vj::runtime::epoch_try_advance_impl(domain);
}

uint64_t vj_epoch_current(const VjEpochDomain* domain) {
    return vj::runtime::epoch_current_impl(domain);
}

bool vj_epoch_is_safe(VjEpochDomain* domain, uint64_t epoch) {
    return vj::runtime::epoch_is_safe_impl(domain, epoch);
}
