#pragma once
/** @file atomics_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/atomics.hpp"
namespace vj::runtime {
void atomic_bool_init_impl(VjAtomicBool* a, bool value);
void atomic_int32_init_impl(VjAtomicInt32* a, int32_t value);
void atomic_uint32_init_impl(VjAtomicUint32* a, uint32_t value);
void atomic_int64_init_impl(VjAtomicInt64* a, int64_t value);
void atomic_uint64_init_impl(VjAtomicUint64* a, uint64_t value);
void atomic_size_init_impl(VjAtomicSize* a, size_t value);
void atomic_ptr_init_impl(VjAtomicPtr* a, void* value);
void atomic_flag_init_impl(VjAtomicFlag* flag);
bool atomic_bool_load_impl(const VjAtomicBool* a, VjMemoryOrder order);
void atomic_bool_store_impl(VjAtomicBool* a, bool value, VjMemoryOrder order);
bool atomic_bool_exchange_impl(VjAtomicBool* a, bool desired, VjMemoryOrder order);
bool atomic_bool_compare_exchange_strong_impl(VjAtomicBool* a, bool* expected,
                                            bool desired, VjMemoryOrder success,
                                            VjMemoryOrder failure);
bool atomic_bool_compare_exchange_weak_impl(VjAtomicBool* a, bool* expected,
                                          bool desired, VjMemoryOrder success,
                                          VjMemoryOrder failure);
int32_t atomic_int32_load_impl(const VjAtomicInt32* a, VjMemoryOrder order);
void atomic_int32_store_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
int32_t atomic_int32_exchange_impl(VjAtomicInt32* a, int32_t desired, VjMemoryOrder order);
bool atomic_int32_compare_exchange_strong_impl(VjAtomicInt32* a, int32_t* expected,
                                             int32_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure);
bool atomic_int32_compare_exchange_weak_impl(VjAtomicInt32* a, int32_t* expected,
                                           int32_t desired, VjMemoryOrder success,
                                           VjMemoryOrder failure);
int32_t atomic_int32_fetch_add_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
int32_t atomic_int32_fetch_sub_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
int32_t atomic_int32_fetch_and_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
int32_t atomic_int32_fetch_or_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
int32_t atomic_int32_fetch_xor_impl(VjAtomicInt32* a, int32_t value, VjMemoryOrder order);
uint32_t atomic_uint32_load_impl(const VjAtomicUint32* a, VjMemoryOrder order);
void atomic_uint32_store_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);
uint32_t atomic_uint32_exchange_impl(VjAtomicUint32* a, uint32_t desired, VjMemoryOrder order);
bool atomic_uint32_compare_exchange_strong_impl(VjAtomicUint32* a, uint32_t* expected,
                                              uint32_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure);
uint32_t atomic_uint32_fetch_add_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);
uint32_t atomic_uint32_fetch_sub_impl(VjAtomicUint32* a, uint32_t value, VjMemoryOrder order);
int64_t atomic_int64_load_impl(const VjAtomicInt64* a, VjMemoryOrder order);
void atomic_int64_store_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);
int64_t atomic_int64_exchange_impl(VjAtomicInt64* a, int64_t desired, VjMemoryOrder order);
bool atomic_int64_compare_exchange_strong_impl(VjAtomicInt64* a, int64_t* expected,
                                             int64_t desired, VjMemoryOrder success,
                                             VjMemoryOrder failure);
int64_t atomic_int64_fetch_add_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);
int64_t atomic_int64_fetch_sub_impl(VjAtomicInt64* a, int64_t value, VjMemoryOrder order);
uint64_t atomic_uint64_load_impl(const VjAtomicUint64* a, VjMemoryOrder order);
void atomic_uint64_store_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);
uint64_t atomic_uint64_exchange_impl(VjAtomicUint64* a, uint64_t desired, VjMemoryOrder order);
bool atomic_uint64_compare_exchange_strong_impl(VjAtomicUint64* a, uint64_t* expected,
                                              uint64_t desired, VjMemoryOrder success,
                                              VjMemoryOrder failure);
uint64_t atomic_uint64_fetch_add_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);
uint64_t atomic_uint64_fetch_sub_impl(VjAtomicUint64* a, uint64_t value, VjMemoryOrder order);
size_t atomic_size_load_impl(const VjAtomicSize* a, VjMemoryOrder order);
void atomic_size_store_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order);
size_t atomic_size_exchange_impl(VjAtomicSize* a, size_t desired, VjMemoryOrder order);
bool atomic_size_compare_exchange_strong_impl(VjAtomicSize* a, size_t* expected,
                                            size_t desired, VjMemoryOrder success,
                                            VjMemoryOrder failure);
size_t atomic_size_fetch_add_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order);
size_t atomic_size_fetch_sub_impl(VjAtomicSize* a, size_t value, VjMemoryOrder order);
void* atomic_ptr_load_impl(const VjAtomicPtr* a, VjMemoryOrder order);
void atomic_ptr_store_impl(VjAtomicPtr* a, void* value, VjMemoryOrder order);
void* atomic_ptr_exchange_impl(VjAtomicPtr* a, void* desired, VjMemoryOrder order);
bool atomic_ptr_compare_exchange_strong_impl(VjAtomicPtr* a, void** expected,
                                           void* desired, VjMemoryOrder success,
                                           VjMemoryOrder failure);
bool atomic_ptr_compare_exchange_weak_impl(VjAtomicPtr* a, void** expected,
                                         void* desired, VjMemoryOrder success,
                                         VjMemoryOrder failure);
bool atomic_flag_test_and_set_impl(VjAtomicFlag* flag, VjMemoryOrder order);
void atomic_flag_clear_impl(VjAtomicFlag* flag, VjMemoryOrder order);
void atomic_thread_fence_impl(VjMemoryOrder order);
void atomic_signal_fence_impl(VjMemoryOrder order);
void spinlock_init_impl(VjSpinlock* lock);
void spinlock_lock_impl(VjSpinlock* lock);
bool spinlock_trylock_impl(VjSpinlock* lock);
void spinlock_unlock_impl(VjSpinlock* lock);
void ticket_lock_init_impl(VjTicketLock* lock);
void ticket_lock_lock_impl(VjTicketLock* lock);
bool ticket_lock_trylock_impl(VjTicketLock* lock);
void ticket_lock_unlock_impl(VjTicketLock* lock);
void rw_spinlock_init_impl(VjRWSpinlock* lock);
void rw_spinlock_read_lock_impl(VjRWSpinlock* lock);
bool rw_spinlock_try_read_lock_impl(VjRWSpinlock* lock);
void rw_spinlock_read_unlock_impl(VjRWSpinlock* lock);
void rw_spinlock_write_lock_impl(VjRWSpinlock* lock);
bool rw_spinlock_try_write_lock_impl(VjRWSpinlock* lock);
void rw_spinlock_write_unlock_impl(VjRWSpinlock* lock);
void seqlock_init_impl(VjSeqLock* lock);
void seqlock_write_lock_impl(VjSeqLock* lock);
void seqlock_write_unlock_impl(VjSeqLock* lock);
uint32_t seqlock_read_begin_impl(const VjSeqLock* lock);
bool seqlock_read_validate_impl(const VjSeqLock* lock, uint32_t start_seq);
void hazard_domain_init_impl(VjHazardDomain* domain);
void hazard_domain_destroy_impl(VjHazardDomain* domain);
VjHazardPointer* hazard_acquire_impl(VjHazardDomain* domain);
void hazard_release_impl(VjHazardDomain* domain, VjHazardPointer* hp);
void hazard_protect_impl(VjHazardPointer* hp, void* ptr);
void hazard_clear_impl(VjHazardPointer* hp);
bool hazard_is_protected_impl(VjHazardDomain* domain, void* ptr);
void epoch_domain_init_impl(VjEpochDomain* domain);
int epoch_register_impl(VjEpochDomain* domain);
void epoch_unregister_impl(VjEpochDomain* domain, int thread_id);
void epoch_enter_impl(VjEpochDomain* domain, int thread_id);
void epoch_exit_impl(VjEpochDomain* domain, int thread_id);
bool epoch_try_advance_impl(VjEpochDomain* domain);
uint64_t epoch_current_impl(const VjEpochDomain* domain);
bool epoch_is_safe_impl(VjEpochDomain* domain, uint64_t epoch);
}  // namespace vj::runtime
