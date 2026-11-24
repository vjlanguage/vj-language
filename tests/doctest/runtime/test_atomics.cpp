/**
 * @file test_atomics.cpp
 * @brief Tests for atomic operations module
 */

#include "doctest/doctest.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/atomics.hpp"


// ============================================================================
// Initialization Tests
// ============================================================================

TEST_CASE("atomic bool init") {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, true);
    REQUIRE_MESSAGE((vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true), "bool should be true");
    
    vj_atomic_bool_init(&a, false);
    REQUIRE_MESSAGE((vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == false), "bool should be false");
}

TEST_CASE("atomic int32 init") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 42);
    REQUIRE_MESSAGE(((42) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "int32 should be 42");
    
    vj_atomic_int32_init(&a, -100);
    REQUIRE_MESSAGE(((-100) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "int32 should be -100");
}

TEST_CASE("atomic uint64 init") {
    VjAtomicUint64 a;
    vj_atomic_uint64_init(&a, 0xDEADBEEFCAFEBABE);
    REQUIRE_MESSAGE((vj_atomic_uint64_load(&a, VJ_MO_SEQ_CST) == 0xDEADBEEFCAFEBABE), "uint64 mismatch");
}

TEST_CASE("atomic ptr init") {
    VjAtomicPtr a;
    int value = 42;
    vj_atomic_ptr_init(&a, &value);
    REQUIRE_MESSAGE((vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &value), "ptr should point to value");
    
    vj_atomic_ptr_init(&a, nullptr);
    REQUIRE_MESSAGE((vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == nullptr), "ptr should be nullptr");
}

// ============================================================================
// Bool Operations Tests
// ============================================================================

TEST_CASE("atomic bool exchange") {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, false);
    
    bool old = vj_atomic_bool_exchange(&a, true, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == false), "old should be false");
    REQUIRE_MESSAGE((vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true), "new should be true");
    
    old = vj_atomic_bool_exchange(&a, false, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == true), "old should be true");
}

TEST_CASE("atomic bool cas") {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, false);
    
    bool expected = false;
    bool success = vj_atomic_bool_compare_exchange_strong(&a, &expected, true,
                                                          VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == true), "CAS should succeed");
    REQUIRE_MESSAGE((vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true), "value should be true");
    
    expected = false;
    success = vj_atomic_bool_compare_exchange_strong(&a, &expected, false,
                                                     VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == false), "CAS should fail");
    REQUIRE_MESSAGE((expected == true), "expected should be updated");
}

// ============================================================================
// Int32 Operations Tests
// ============================================================================

TEST_CASE("atomic int32 exchange") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 10);

    int32_t const old = vj_atomic_int32_exchange(&a, 20, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((10) == (old)), "old should be 10");
    REQUIRE_MESSAGE(((20) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "new should be 20");
}

TEST_CASE("atomic int32 cas") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 100);
    
    int32_t expected = 100;
    bool success = vj_atomic_int32_compare_exchange_strong(&a, &expected, 200,
                                                           VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == true), "CAS should succeed");
    REQUIRE_MESSAGE(((200) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 200");
    
    expected = 100;
    success = vj_atomic_int32_compare_exchange_strong(&a, &expected, 300,
                                                      VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == false), "CAS should fail");
    REQUIRE_MESSAGE(((200) == (expected)), "expected should be updated");
}

TEST_CASE("atomic int32 fetch add") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0);
    
    int32_t old = vj_atomic_int32_fetch_add(&a, 5, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((0) == (old)), "old should be 0");
    REQUIRE_MESSAGE(((5) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 5");
    
    old = vj_atomic_int32_fetch_add(&a, 10, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((5) == (old)), "old should be 5");
    REQUIRE_MESSAGE(((15) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 15");
}

TEST_CASE("atomic int32 fetch sub") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 100);

    int32_t const old = vj_atomic_int32_fetch_sub(&a, 30, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((100) == (old)), "old should be 100");
    REQUIRE_MESSAGE(((70) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 70");
}

TEST_CASE("atomic int32 fetch and") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0xFF);

    int32_t const old = vj_atomic_int32_fetch_and(&a, 0x0F, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((0xFF) == (old)), "old should be 0xFF");
    REQUIRE_MESSAGE(((0x0F) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 0x0F");
}

TEST_CASE("atomic int32 fetch or") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0x0F);

    int32_t const old = vj_atomic_int32_fetch_or(&a, 0xF0, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((0x0F) == (old)), "old should be 0x0F");
    REQUIRE_MESSAGE(((0xFF) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 0xFF");
}

TEST_CASE("atomic int32 fetch xor") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0xFF);

    int32_t const old = vj_atomic_int32_fetch_xor(&a, 0x0F, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((0xFF) == (old)), "old should be 0xFF");
    REQUIRE_MESSAGE(((0xF0) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "value should be 0xF0");
}

// ============================================================================
// Pointer Operations Tests
// ============================================================================

TEST_CASE("atomic ptr exchange") {
    VjAtomicPtr a;
    int v1 = 1;
    int v2 = 2;
    vj_atomic_ptr_init(&a, &v1);

    void const* old = vj_atomic_ptr_exchange(&a, &v2, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == &v1), "old should be &v1");
    REQUIRE_MESSAGE((vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &v2), "new should be &v2");
}

TEST_CASE("atomic ptr cas") {
    VjAtomicPtr a;
    int v1 = 1;
    int v2 = 2;
    int v3 = 3;
    vj_atomic_ptr_init(&a, &v1);
    
    void* expected = &v1;
    bool success = vj_atomic_ptr_compare_exchange_strong(&a, &expected, &v2,
                                                         VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == true), "CAS should succeed");
    REQUIRE_MESSAGE((vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &v2), "value should be &v2");
    
    expected = &v3;
    success = vj_atomic_ptr_compare_exchange_strong(&a, &expected, &v1,
                                                    VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((success == false), "CAS should fail");
    REQUIRE_MESSAGE((expected == &v2), "expected should be updated");
}

// ============================================================================
// Flag Operations Tests
// ============================================================================

TEST_CASE("atomic flag operations") {
    VjAtomicFlag flag;
    vj_atomic_flag_init(&flag);
    
    bool was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((was_set == false), "flag should not have been set");
    
    was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((was_set == true), "flag should have been set");
    
    vj_atomic_flag_clear(&flag, VJ_MO_SEQ_CST);
    
    was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((was_set == false), "flag should be clear");
}

// ============================================================================
// Spinlock Tests
// ============================================================================

TEST_CASE("spinlock basic") {
    VjSpinlock lock;
    vj_spinlock_init(&lock);
    
    REQUIRE_MESSAGE((vj_spinlock_trylock(&lock) == true), "should acquire lock");
    REQUIRE_MESSAGE((vj_spinlock_trylock(&lock) == false), "should fail to acquire");
    
    vj_spinlock_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_spinlock_trylock(&lock) == true), "should acquire again");
    vj_spinlock_unlock(&lock);
}

TEST_CASE("spinlock lock unlock") {
    VjSpinlock lock;
    vj_spinlock_init(&lock);
    
    vj_spinlock_lock(&lock);
    REQUIRE_MESSAGE((vj_spinlock_trylock(&lock) == false), "should not acquire while held");
    vj_spinlock_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_spinlock_trylock(&lock) == true), "should acquire after unlock");
    vj_spinlock_unlock(&lock);
}

// ============================================================================
// Ticket Lock Tests
// ============================================================================

TEST_CASE("ticket lock basic") {
    VjTicketLock lock;
    vj_ticket_lock_init(&lock);
    
    REQUIRE_MESSAGE((vj_ticket_lock_trylock(&lock) == true), "should acquire lock");
    REQUIRE_MESSAGE((vj_ticket_lock_trylock(&lock) == false), "should fail to acquire");
    
    vj_ticket_lock_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_ticket_lock_trylock(&lock) == true), "should acquire again");
    vj_ticket_lock_unlock(&lock);
}

TEST_CASE("ticket lock lock unlock") {
    VjTicketLock lock;
    vj_ticket_lock_init(&lock);
    
    vj_ticket_lock_lock(&lock);
    REQUIRE_MESSAGE((vj_ticket_lock_trylock(&lock) == false), "should not acquire while held");
    vj_ticket_lock_unlock(&lock);
}

// ============================================================================
// RW Spinlock Tests
// ============================================================================

TEST_CASE("rw spinlock read") {
    VjRWSpinlock lock;
    vj_rw_spinlock_init(&lock);
    
    REQUIRE_MESSAGE((vj_rw_spinlock_try_read_lock(&lock) == true), "reader 1 should acquire");
    REQUIRE_MESSAGE((vj_rw_spinlock_try_read_lock(&lock) == true), "reader 2 should acquire");
    REQUIRE_MESSAGE((vj_rw_spinlock_try_write_lock(&lock) == false), "writer should not acquire");
    
    vj_rw_spinlock_read_unlock(&lock);
    vj_rw_spinlock_read_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_rw_spinlock_try_write_lock(&lock) == true), "writer should acquire now");
    vj_rw_spinlock_write_unlock(&lock);
}

TEST_CASE("rw spinlock write") {
    VjRWSpinlock lock;
    vj_rw_spinlock_init(&lock);
    
    REQUIRE_MESSAGE((vj_rw_spinlock_try_write_lock(&lock) == true), "writer should acquire");
    REQUIRE_MESSAGE((vj_rw_spinlock_try_write_lock(&lock) == false), "writer 2 should not acquire");
    REQUIRE_MESSAGE((vj_rw_spinlock_try_read_lock(&lock) == false), "reader should not acquire");
    
    vj_rw_spinlock_write_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_rw_spinlock_try_read_lock(&lock) == true), "reader should acquire now");
    vj_rw_spinlock_read_unlock(&lock);
}

// ============================================================================
// Sequence Lock Tests
// ============================================================================

TEST_CASE("seqlock basic") {
    VjSeqLock lock;
    vj_seqlock_init(&lock);
    
    uint32_t seq = vj_seqlock_read_begin(&lock);
    REQUIRE_MESSAGE((vj_seqlock_read_validate(&lock, seq) == true), "read should be valid");
    
    vj_seqlock_write_lock(&lock);
    vj_seqlock_write_unlock(&lock);
    
    REQUIRE_MESSAGE((vj_seqlock_read_validate(&lock, seq) == false), "old read should be invalid");
    
    seq = vj_seqlock_read_begin(&lock);
    REQUIRE_MESSAGE((vj_seqlock_read_validate(&lock, seq) == true), "new read should be valid");
}

// ============================================================================
// Hazard Pointer Tests
// ============================================================================

TEST_CASE("hazard domain init") {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    REQUIRE_MESSAGE((domain.head == nullptr), "head should be nullptr");
    REQUIRE_MESSAGE((vj_atomic_size_load(&domain.count, VJ_MO_RELAXED) == 0), "count should be 0");
    
    vj_hazard_domain_destroy(&domain);
}

TEST_CASE("hazard acquire release") {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    VjHazardPointer* hp = vj_hazard_acquire(&domain);
    REQUIRE_MESSAGE((hp != nullptr), "should acquire hazard pointer");
    
    vj_hazard_release(&domain, hp);
    
    VjHazardPointer* hp2 = vj_hazard_acquire(&domain);
    REQUIRE_MESSAGE((hp2 == hp), "should reuse slot");
    
    vj_hazard_release(&domain, hp2);
    vj_hazard_domain_destroy(&domain);
}

TEST_CASE("hazard protect") {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    int value = 42;
    
    VjHazardPointer* hp = vj_hazard_acquire(&domain);
    REQUIRE_MESSAGE((hp != nullptr), "should acquire");
    
    vj_hazard_protect(hp, &value);
    REQUIRE_MESSAGE((vj_hazard_is_protected(&domain, &value) == true), "should be protected");
    
    vj_hazard_clear(hp);
    REQUIRE_MESSAGE((vj_hazard_is_protected(&domain, &value) == false), "should not be protected");
    
    vj_hazard_release(&domain, hp);
    vj_hazard_domain_destroy(&domain);
}

// ============================================================================
// Epoch Domain Tests
// ============================================================================

TEST_CASE("epoch domain init") {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);
    
    REQUIRE_MESSAGE((vj_epoch_current(&domain) == 0), "epoch should be 0");
}

TEST_CASE("epoch register unregister") {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    int const tid = vj_epoch_register(&domain);
    REQUIRE_MESSAGE((tid >= 0), "should get valid thread id");
    REQUIRE_MESSAGE((tid < VJ_MAX_HAZARD_THREADS), "tid should be in range");
    
    vj_epoch_unregister(&domain, tid);

    int const tid2 = vj_epoch_register(&domain);
    REQUIRE_MESSAGE((tid2 == tid), "should reuse slot");
    
    vj_epoch_unregister(&domain, tid2);
}

TEST_CASE("epoch enter exit") {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    int const tid = vj_epoch_register(&domain);

    vj_epoch_enter(&domain, tid);
    vj_epoch_exit(&domain, tid);
    
    vj_epoch_unregister(&domain, tid);
}

TEST_CASE("epoch advance") {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);
    
    REQUIRE_MESSAGE((vj_epoch_try_advance(&domain) == true), "should advance");
    REQUIRE_MESSAGE((vj_epoch_current(&domain) == 1), "epoch should be 1");
    
    REQUIRE_MESSAGE((vj_epoch_try_advance(&domain) == true), "should advance again");
    REQUIRE_MESSAGE((vj_epoch_current(&domain) == 2), "epoch should be 2");
}

TEST_CASE("epoch is safe") {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    uint64_t const old_epoch = vj_epoch_current(&domain);

    vj_epoch_try_advance(&domain);
    vj_epoch_try_advance(&domain);
    
    REQUIRE_MESSAGE((vj_epoch_is_safe(&domain, old_epoch) == true), "old epoch should be safe");
}

// ============================================================================
// Memory Order Tests
// ============================================================================

TEST_CASE("memory orders") {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0);
    
    vj_atomic_int32_store(&a, 1, VJ_MO_RELAXED);
    REQUIRE_MESSAGE(((1) == (vj_atomic_int32_load(&a, VJ_MO_RELAXED))), "relaxed should work");
    
    vj_atomic_int32_store(&a, 2, VJ_MO_RELEASE);
    REQUIRE_MESSAGE(((2) == (vj_atomic_int32_load(&a, VJ_MO_ACQUIRE))), "acq/rel should work");
    
    vj_atomic_int32_store(&a, 3, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE(((3) == (vj_atomic_int32_load(&a, VJ_MO_SEQ_CST))), "seq_cst should work");
}

TEST_CASE("thread fence") {
    vj_atomic_thread_fence(VJ_MO_RELAXED);
    vj_atomic_thread_fence(VJ_MO_ACQUIRE);
    vj_atomic_thread_fence(VJ_MO_RELEASE);
    vj_atomic_thread_fence(VJ_MO_ACQ_REL);
    vj_atomic_thread_fence(VJ_MO_SEQ_CST);
}

TEST_CASE("signal fence") {
    vj_atomic_signal_fence(VJ_MO_RELAXED);
    vj_atomic_signal_fence(VJ_MO_SEQ_CST);
}

// ============================================================================
// Size Operations Tests
// ============================================================================

TEST_CASE("atomic size operations") {
    VjAtomicSize a;
    vj_atomic_size_init(&a, 100);
    
    REQUIRE_MESSAGE((vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 100), "should be 100");
    
    vj_atomic_size_store(&a, 200, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 200), "should be 200");
    
    size_t old = vj_atomic_size_exchange(&a, 300, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == 200), "old should be 200");
    
    old = vj_atomic_size_fetch_add(&a, 50, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == 300), "old should be 300");
    REQUIRE_MESSAGE((vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 350), "should be 350");
    
    old = vj_atomic_size_fetch_sub(&a, 100, VJ_MO_SEQ_CST);
    REQUIRE_MESSAGE((old == 350), "old should be 350");
    REQUIRE_MESSAGE((vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 250), "should be 250");
}

// ============================================================================
