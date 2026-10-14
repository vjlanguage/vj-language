/**
 * @file test_atomics.cpp
 * @brief Tests for atomic operations module
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/atomics.hpp"


// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    fflush(stdout); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               msg, __FILE__, __LINE__); \
        tests_failed++; \
        tests_passed--; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b, msg) ASSERT((a) == (b), msg)

// ============================================================================
// Initialization Tests
// ============================================================================

TEST(atomic_bool_init) {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, true);
    ASSERT(vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true, "bool should be true");
    
    vj_atomic_bool_init(&a, false);
    ASSERT(vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == false, "bool should be false");
}

TEST(atomic_int32_init) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 42);
    ASSERT_EQ(42, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "int32 should be 42");
    
    vj_atomic_int32_init(&a, -100);
    ASSERT_EQ(-100, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "int32 should be -100");
}

TEST(atomic_uint64_init) {
    VjAtomicUint64 a;
    vj_atomic_uint64_init(&a, 0xDEADBEEFCAFEBABE);
    ASSERT(vj_atomic_uint64_load(&a, VJ_MO_SEQ_CST) == 0xDEADBEEFCAFEBABE, "uint64 mismatch");
}

TEST(atomic_ptr_init) {
    VjAtomicPtr a;
    int value = 42;
    vj_atomic_ptr_init(&a, &value);
    ASSERT(vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &value, "ptr should point to value");
    
    vj_atomic_ptr_init(&a, nullptr);
    ASSERT(vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == nullptr, "ptr should be nullptr");
}

// ============================================================================
// Bool Operations Tests
// ============================================================================

TEST(atomic_bool_exchange) {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, false);
    
    bool old = vj_atomic_bool_exchange(&a, true, VJ_MO_SEQ_CST);
    ASSERT(old == false, "old should be false");
    ASSERT(vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true, "new should be true");
    
    old = vj_atomic_bool_exchange(&a, false, VJ_MO_SEQ_CST);
    ASSERT(old == true, "old should be true");
}

TEST(atomic_bool_cas) {
    VjAtomicBool a;
    vj_atomic_bool_init(&a, false);
    
    bool expected = false;
    bool success = vj_atomic_bool_compare_exchange_strong(&a, &expected, true,
                                                          VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == true, "CAS should succeed");
    ASSERT(vj_atomic_bool_load(&a, VJ_MO_SEQ_CST) == true, "value should be true");
    
    expected = false;
    success = vj_atomic_bool_compare_exchange_strong(&a, &expected, false,
                                                     VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == false, "CAS should fail");
    ASSERT(expected == true, "expected should be updated");
}

// ============================================================================
// Int32 Operations Tests
// ============================================================================

TEST(atomic_int32_exchange) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 10);

    int32_t const old = vj_atomic_int32_exchange(&a, 20, VJ_MO_SEQ_CST);
    ASSERT_EQ(10, old, "old should be 10");
    ASSERT_EQ(20, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "new should be 20");
}

TEST(atomic_int32_cas) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 100);
    
    int32_t expected = 100;
    bool success = vj_atomic_int32_compare_exchange_strong(&a, &expected, 200,
                                                           VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == true, "CAS should succeed");
    ASSERT_EQ(200, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 200");
    
    expected = 100;
    success = vj_atomic_int32_compare_exchange_strong(&a, &expected, 300,
                                                      VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == false, "CAS should fail");
    ASSERT_EQ(200, expected, "expected should be updated");
}

TEST(atomic_int32_fetch_add) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0);
    
    int32_t old = vj_atomic_int32_fetch_add(&a, 5, VJ_MO_SEQ_CST);
    ASSERT_EQ(0, old, "old should be 0");
    ASSERT_EQ(5, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 5");
    
    old = vj_atomic_int32_fetch_add(&a, 10, VJ_MO_SEQ_CST);
    ASSERT_EQ(5, old, "old should be 5");
    ASSERT_EQ(15, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 15");
}

TEST(atomic_int32_fetch_sub) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 100);

    int32_t const old = vj_atomic_int32_fetch_sub(&a, 30, VJ_MO_SEQ_CST);
    ASSERT_EQ(100, old, "old should be 100");
    ASSERT_EQ(70, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 70");
}

TEST(atomic_int32_fetch_and) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0xFF);

    int32_t const old = vj_atomic_int32_fetch_and(&a, 0x0F, VJ_MO_SEQ_CST);
    ASSERT_EQ(0xFF, old, "old should be 0xFF");
    ASSERT_EQ(0x0F, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 0x0F");
}

TEST(atomic_int32_fetch_or) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0x0F);

    int32_t const old = vj_atomic_int32_fetch_or(&a, 0xF0, VJ_MO_SEQ_CST);
    ASSERT_EQ(0x0F, old, "old should be 0x0F");
    ASSERT_EQ(0xFF, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 0xFF");
}

TEST(atomic_int32_fetch_xor) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0xFF);

    int32_t const old = vj_atomic_int32_fetch_xor(&a, 0x0F, VJ_MO_SEQ_CST);
    ASSERT_EQ(0xFF, old, "old should be 0xFF");
    ASSERT_EQ(0xF0, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "value should be 0xF0");
}

// ============================================================================
// Pointer Operations Tests
// ============================================================================

TEST(atomic_ptr_exchange) {
    VjAtomicPtr a;
    int v1 = 1;
    int v2 = 2;
    vj_atomic_ptr_init(&a, &v1);

    void const* old = vj_atomic_ptr_exchange(&a, &v2, VJ_MO_SEQ_CST);
    ASSERT(old == &v1, "old should be &v1");
    ASSERT(vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &v2, "new should be &v2");
}

TEST(atomic_ptr_cas) {
    VjAtomicPtr a;
    int v1 = 1;
    int v2 = 2;
    int v3 = 3;
    vj_atomic_ptr_init(&a, &v1);
    
    void* expected = &v1;
    bool success = vj_atomic_ptr_compare_exchange_strong(&a, &expected, &v2,
                                                         VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == true, "CAS should succeed");
    ASSERT(vj_atomic_ptr_load(&a, VJ_MO_SEQ_CST) == &v2, "value should be &v2");
    
    expected = &v3;
    success = vj_atomic_ptr_compare_exchange_strong(&a, &expected, &v1,
                                                    VJ_MO_SEQ_CST, VJ_MO_SEQ_CST);
    ASSERT(success == false, "CAS should fail");
    ASSERT(expected == &v2, "expected should be updated");
}

// ============================================================================
// Flag Operations Tests
// ============================================================================

TEST(atomic_flag_operations) {
    VjAtomicFlag flag;
    vj_atomic_flag_init(&flag);
    
    bool was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    ASSERT(was_set == false, "flag should not have been set");
    
    was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    ASSERT(was_set == true, "flag should have been set");
    
    vj_atomic_flag_clear(&flag, VJ_MO_SEQ_CST);
    
    was_set = vj_atomic_flag_test_and_set(&flag, VJ_MO_SEQ_CST);
    ASSERT(was_set == false, "flag should be clear");
}

// ============================================================================
// Spinlock Tests
// ============================================================================

TEST(spinlock_basic) {
    VjSpinlock lock;
    vj_spinlock_init(&lock);
    
    ASSERT(vj_spinlock_trylock(&lock) == true, "should acquire lock");
    ASSERT(vj_spinlock_trylock(&lock) == false, "should fail to acquire");
    
    vj_spinlock_unlock(&lock);
    
    ASSERT(vj_spinlock_trylock(&lock) == true, "should acquire again");
    vj_spinlock_unlock(&lock);
}

TEST(spinlock_lock_unlock) {
    VjSpinlock lock;
    vj_spinlock_init(&lock);
    
    vj_spinlock_lock(&lock);
    ASSERT(vj_spinlock_trylock(&lock) == false, "should not acquire while held");
    vj_spinlock_unlock(&lock);
    
    ASSERT(vj_spinlock_trylock(&lock) == true, "should acquire after unlock");
    vj_spinlock_unlock(&lock);
}

// ============================================================================
// Ticket Lock Tests
// ============================================================================

TEST(ticket_lock_basic) {
    VjTicketLock lock;
    vj_ticket_lock_init(&lock);
    
    ASSERT(vj_ticket_lock_trylock(&lock) == true, "should acquire lock");
    ASSERT(vj_ticket_lock_trylock(&lock) == false, "should fail to acquire");
    
    vj_ticket_lock_unlock(&lock);
    
    ASSERT(vj_ticket_lock_trylock(&lock) == true, "should acquire again");
    vj_ticket_lock_unlock(&lock);
}

TEST(ticket_lock_lock_unlock) {
    VjTicketLock lock;
    vj_ticket_lock_init(&lock);
    
    vj_ticket_lock_lock(&lock);
    ASSERT(vj_ticket_lock_trylock(&lock) == false, "should not acquire while held");
    vj_ticket_lock_unlock(&lock);
}

// ============================================================================
// RW Spinlock Tests
// ============================================================================

TEST(rw_spinlock_read) {
    VjRWSpinlock lock;
    vj_rw_spinlock_init(&lock);
    
    ASSERT(vj_rw_spinlock_try_read_lock(&lock) == true, "reader 1 should acquire");
    ASSERT(vj_rw_spinlock_try_read_lock(&lock) == true, "reader 2 should acquire");
    ASSERT(vj_rw_spinlock_try_write_lock(&lock) == false, "writer should not acquire");
    
    vj_rw_spinlock_read_unlock(&lock);
    vj_rw_spinlock_read_unlock(&lock);
    
    ASSERT(vj_rw_spinlock_try_write_lock(&lock) == true, "writer should acquire now");
    vj_rw_spinlock_write_unlock(&lock);
}

TEST(rw_spinlock_write) {
    VjRWSpinlock lock;
    vj_rw_spinlock_init(&lock);
    
    ASSERT(vj_rw_spinlock_try_write_lock(&lock) == true, "writer should acquire");
    ASSERT(vj_rw_spinlock_try_write_lock(&lock) == false, "writer 2 should not acquire");
    ASSERT(vj_rw_spinlock_try_read_lock(&lock) == false, "reader should not acquire");
    
    vj_rw_spinlock_write_unlock(&lock);
    
    ASSERT(vj_rw_spinlock_try_read_lock(&lock) == true, "reader should acquire now");
    vj_rw_spinlock_read_unlock(&lock);
}

// ============================================================================
// Sequence Lock Tests
// ============================================================================

TEST(seqlock_basic) {
    VjSeqLock lock;
    vj_seqlock_init(&lock);
    
    uint32_t seq = vj_seqlock_read_begin(&lock);
    ASSERT(vj_seqlock_read_validate(&lock, seq) == true, "read should be valid");
    
    vj_seqlock_write_lock(&lock);
    vj_seqlock_write_unlock(&lock);
    
    ASSERT(vj_seqlock_read_validate(&lock, seq) == false, "old read should be invalid");
    
    seq = vj_seqlock_read_begin(&lock);
    ASSERT(vj_seqlock_read_validate(&lock, seq) == true, "new read should be valid");
}

// ============================================================================
// Hazard Pointer Tests
// ============================================================================

TEST(hazard_domain_init) {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    ASSERT(domain.head == nullptr, "head should be nullptr");
    ASSERT(vj_atomic_size_load(&domain.count, VJ_MO_RELAXED) == 0, "count should be 0");
    
    vj_hazard_domain_destroy(&domain);
}

TEST(hazard_acquire_release) {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    VjHazardPointer* hp = vj_hazard_acquire(&domain);
    ASSERT(hp != nullptr, "should acquire hazard pointer");
    
    vj_hazard_release(&domain, hp);
    
    VjHazardPointer* hp2 = vj_hazard_acquire(&domain);
    ASSERT(hp2 == hp, "should reuse slot");
    
    vj_hazard_release(&domain, hp2);
    vj_hazard_domain_destroy(&domain);
}

TEST(hazard_protect) {
    VjHazardDomain domain;
    vj_hazard_domain_init(&domain);
    
    int value = 42;
    
    VjHazardPointer* hp = vj_hazard_acquire(&domain);
    ASSERT(hp != nullptr, "should acquire");
    
    vj_hazard_protect(hp, &value);
    ASSERT(vj_hazard_is_protected(&domain, &value) == true, "should be protected");
    
    vj_hazard_clear(hp);
    ASSERT(vj_hazard_is_protected(&domain, &value) == false, "should not be protected");
    
    vj_hazard_release(&domain, hp);
    vj_hazard_domain_destroy(&domain);
}

// ============================================================================
// Epoch Domain Tests
// ============================================================================

TEST(epoch_domain_init) {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);
    
    ASSERT(vj_epoch_current(&domain) == 0, "epoch should be 0");
}

TEST(epoch_register_unregister) {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    int const tid = vj_epoch_register(&domain);
    ASSERT(tid >= 0, "should get valid thread id");
    ASSERT(tid < VJ_MAX_HAZARD_THREADS, "tid should be in range");
    
    vj_epoch_unregister(&domain, tid);

    int const tid2 = vj_epoch_register(&domain);
    ASSERT(tid2 == tid, "should reuse slot");
    
    vj_epoch_unregister(&domain, tid2);
}

TEST(epoch_enter_exit) {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    int const tid = vj_epoch_register(&domain);

    vj_epoch_enter(&domain, tid);
    vj_epoch_exit(&domain, tid);
    
    vj_epoch_unregister(&domain, tid);
}

TEST(epoch_advance) {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);
    
    ASSERT(vj_epoch_try_advance(&domain) == true, "should advance");
    ASSERT(vj_epoch_current(&domain) == 1, "epoch should be 1");
    
    ASSERT(vj_epoch_try_advance(&domain) == true, "should advance again");
    ASSERT(vj_epoch_current(&domain) == 2, "epoch should be 2");
}

TEST(epoch_is_safe) {
    VjEpochDomain domain;
    vj_epoch_domain_init(&domain);

    uint64_t const old_epoch = vj_epoch_current(&domain);

    vj_epoch_try_advance(&domain);
    vj_epoch_try_advance(&domain);
    
    ASSERT(vj_epoch_is_safe(&domain, old_epoch) == true, "old epoch should be safe");
}

// ============================================================================
// Memory Order Tests
// ============================================================================

TEST(memory_orders) {
    VjAtomicInt32 a;
    vj_atomic_int32_init(&a, 0);
    
    vj_atomic_int32_store(&a, 1, VJ_MO_RELAXED);
    ASSERT_EQ(1, vj_atomic_int32_load(&a, VJ_MO_RELAXED), "relaxed should work");
    
    vj_atomic_int32_store(&a, 2, VJ_MO_RELEASE);
    ASSERT_EQ(2, vj_atomic_int32_load(&a, VJ_MO_ACQUIRE), "acq/rel should work");
    
    vj_atomic_int32_store(&a, 3, VJ_MO_SEQ_CST);
    ASSERT_EQ(3, vj_atomic_int32_load(&a, VJ_MO_SEQ_CST), "seq_cst should work");
}

TEST(thread_fence) {
    vj_atomic_thread_fence(VJ_MO_RELAXED);
    vj_atomic_thread_fence(VJ_MO_ACQUIRE);
    vj_atomic_thread_fence(VJ_MO_RELEASE);
    vj_atomic_thread_fence(VJ_MO_ACQ_REL);
    vj_atomic_thread_fence(VJ_MO_SEQ_CST);
}

TEST(signal_fence) {
    vj_atomic_signal_fence(VJ_MO_RELAXED);
    vj_atomic_signal_fence(VJ_MO_SEQ_CST);
}

// ============================================================================
// Size Operations Tests
// ============================================================================

TEST(atomic_size_operations) {
    VjAtomicSize a;
    vj_atomic_size_init(&a, 100);
    
    ASSERT(vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 100, "should be 100");
    
    vj_atomic_size_store(&a, 200, VJ_MO_SEQ_CST);
    ASSERT(vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 200, "should be 200");
    
    size_t old = vj_atomic_size_exchange(&a, 300, VJ_MO_SEQ_CST);
    ASSERT(old == 200, "old should be 200");
    
    old = vj_atomic_size_fetch_add(&a, 50, VJ_MO_SEQ_CST);
    ASSERT(old == 300, "old should be 300");
    ASSERT(vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 350, "should be 350");
    
    old = vj_atomic_size_fetch_sub(&a, 100, VJ_MO_SEQ_CST);
    ASSERT(old == 350, "old should be 350");
    ASSERT(vj_atomic_size_load(&a, VJ_MO_SEQ_CST) == 250, "should be 250");
}

// ============================================================================
// Main
// ============================================================================

static void run_atomic_value_tests(void) {
    RUN_TEST(atomic_bool_init);
    RUN_TEST(atomic_int32_init);
    RUN_TEST(atomic_uint64_init);
    RUN_TEST(atomic_ptr_init);
    RUN_TEST(atomic_bool_exchange);
    RUN_TEST(atomic_bool_cas);
    RUN_TEST(atomic_int32_exchange);
    RUN_TEST(atomic_int32_cas);
    RUN_TEST(atomic_int32_fetch_add);
    RUN_TEST(atomic_int32_fetch_sub);
}

static void run_atomic_lock_tests(void) {
    RUN_TEST(atomic_int32_fetch_and);
    RUN_TEST(atomic_int32_fetch_or);
    RUN_TEST(atomic_int32_fetch_xor);
    RUN_TEST(atomic_ptr_exchange);
    RUN_TEST(atomic_ptr_cas);
    RUN_TEST(atomic_flag_operations);
    RUN_TEST(spinlock_basic);
    RUN_TEST(spinlock_lock_unlock);
    RUN_TEST(ticket_lock_basic);
    RUN_TEST(ticket_lock_lock_unlock);
}

static void run_atomic_domain_tests(void) {
    RUN_TEST(rw_spinlock_read);
    RUN_TEST(rw_spinlock_write);
    RUN_TEST(seqlock_basic);
    RUN_TEST(hazard_domain_init);
    RUN_TEST(hazard_acquire_release);
    RUN_TEST(hazard_protect);
    RUN_TEST(epoch_domain_init);
    RUN_TEST(epoch_register_unregister);
    RUN_TEST(epoch_enter_exit);
    RUN_TEST(epoch_advance);
    RUN_TEST(epoch_is_safe);
}

static void run_atomic_memory_tests(void) {
    RUN_TEST(memory_orders);
    RUN_TEST(thread_fence);
    RUN_TEST(signal_fence);
    RUN_TEST(atomic_size_operations);
}

int main(void) {
    printf("\n");
    printf("================================================\n");
    printf("        VJ Language Atomics Tests\n");
    printf("================================================\n\n");

    run_atomic_value_tests();
    run_atomic_lock_tests();
    run_atomic_domain_tests();
    run_atomic_memory_tests();
    
    printf("================================================\n");
    printf("                  Summary\n");
    printf("================================================\n");
    printf("  Tests run:    %d\n", tests_run);
    printf("  Tests passed: %d\n", tests_passed);
    printf("  Tests failed: %d\n", tests_failed);
    printf("================================================\n\n");
    
    return tests_failed > 0 ? 1 : 0;
}
