/**
 * @file test_lockfree.cpp
 * @brief Tests for lock-free data structures
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/lockfree.hpp"
#include "vj/lockfree_view.hpp"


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
#define ASSERT_TRUE(x, msg) ASSERT((x), msg)
#define ASSERT_FALSE(x, msg) ASSERT(!(x), msg)

// ============================================================================
// MPMC Queue Tests
// ============================================================================

TEST(mpmc_queue_init) {
    vj::MpmcQueueGuard queue(16);
    ASSERT_TRUE(queue, "should init");
    ASSERT_TRUE(queue.view().empty(), "should be empty");
    ASSERT_FALSE(vj_mpmc_queue_is_full(queue.raw()), "should not be full");
}

TEST(mpmc_queue_init_non_power_of_2) {
    VjMPMCQueue queue;
    ASSERT_FALSE(vj_mpmc_queue_init(&queue, 15), "should fail for non-power-of-2");
}

TEST(mpmc_queue_enqueue_dequeue) {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 16);
    
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 42), "should enqueue");
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 43), "should enqueue");
    
    uint64_t value;
    ASSERT_TRUE(vj_mpmc_queue_dequeue(&queue, &value), "should dequeue");
    ASSERT_EQ(value, 42, "should be 42");
    
    ASSERT_TRUE(vj_mpmc_queue_dequeue(&queue, &value), "should dequeue");
    ASSERT_EQ(value, 43, "should be 43");
    
    ASSERT_FALSE(vj_mpmc_queue_dequeue(&queue, &value), "should fail on empty");
    
    vj_mpmc_queue_destroy(&queue);
}

TEST(mpmc_queue_full) {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 4);
    
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 1), "enqueue 1");
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 2), "enqueue 2");
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 3), "enqueue 3");
    ASSERT_TRUE(vj_mpmc_queue_enqueue(&queue, 4), "enqueue 4");
    ASSERT_FALSE(vj_mpmc_queue_enqueue(&queue, 5), "should fail when full");
    
    ASSERT_TRUE(vj_mpmc_queue_is_full(&queue), "should be full");
    
    uint64_t v;
    vj_mpmc_queue_dequeue(&queue, &v);
    ASSERT_FALSE(vj_mpmc_queue_is_full(&queue), "should not be full after dequeue");
    
    vj_mpmc_queue_destroy(&queue);
}

TEST(mpmc_queue_size) {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 16);
    
    ASSERT_EQ(vj_mpmc_queue_size(&queue), 0, "size should be 0");
    
    vj_mpmc_queue_enqueue(&queue, 1);
    vj_mpmc_queue_enqueue(&queue, 2);
    ASSERT_EQ(vj_mpmc_queue_size(&queue), 2, "size should be 2");
    
    uint64_t v;
    vj_mpmc_queue_dequeue(&queue, &v);
    ASSERT_EQ(vj_mpmc_queue_size(&queue), 1, "size should be 1");
    
    vj_mpmc_queue_destroy(&queue);
}

// ============================================================================
// Lock-Free Stack Tests
// ============================================================================

TEST(lf_stack_init) {
    vj::LockFreeStackGuard stack;
    ASSERT_TRUE(stack, "should init");
    ASSERT_TRUE(vj_lf_stack_is_empty(stack.raw()), "should be empty");
    ASSERT_EQ(stack.size(), 0, "size should be 0");
}

TEST(lf_stack_push_pop) {
    VjLFStack stack;
    vj_lf_stack_init(&stack);
    
    ASSERT_TRUE(vj_lf_stack_push(&stack, 10), "push 10");
    ASSERT_TRUE(vj_lf_stack_push(&stack, 20), "push 20");
    ASSERT_TRUE(vj_lf_stack_push(&stack, 30), "push 30");
    
    ASSERT_EQ(vj_lf_stack_size(&stack), 3, "size should be 3");
    
    uint64_t value;
    ASSERT_TRUE(vj_lf_stack_pop(&stack, &value), "pop");
    ASSERT_EQ(value, 30, "should be 30 (LIFO)");
    
    ASSERT_TRUE(vj_lf_stack_pop(&stack, &value), "pop");
    ASSERT_EQ(value, 20, "should be 20");
    
    ASSERT_TRUE(vj_lf_stack_pop(&stack, &value), "pop");
    ASSERT_EQ(value, 10, "should be 10");
    
    ASSERT_FALSE(vj_lf_stack_pop(&stack, &value), "should fail on empty");
    
    vj_lf_stack_destroy(&stack);
}

TEST(lf_stack_empty_pop) {
    VjLFStack stack;
    vj_lf_stack_init(&stack);
    
    uint64_t value;
    ASSERT_FALSE(vj_lf_stack_pop(&stack, &value), "pop on empty should fail");
    
    vj_lf_stack_destroy(&stack);
}

// ============================================================================
// Lock-Free List Tests
// ============================================================================

TEST(lf_list_init) {
    vj::LockFreeListGuard list;
    ASSERT_TRUE(list, "should init");
    ASSERT_EQ(list.size(), 0, "size should be 0");
}

TEST(lf_list_insert_find) {
    VjLFList list;
    vj_lf_list_init(&list);
    
    ASSERT_TRUE(vj_lf_list_insert(&list, 10, 100), "insert 10");
    ASSERT_TRUE(vj_lf_list_insert(&list, 20, 200), "insert 20");
    ASSERT_TRUE(vj_lf_list_insert(&list, 15, 150), "insert 15");
    
    ASSERT_EQ(vj_lf_list_size(&list), 3, "size should be 3");
    
    uint64_t value;
    ASSERT_TRUE(vj_lf_list_find(&list, 10, &value), "find 10");
    ASSERT_EQ(value, 100, "value should be 100");
    
    ASSERT_TRUE(vj_lf_list_find(&list, 15, &value), "find 15");
    ASSERT_EQ(value, 150, "value should be 150");
    
    ASSERT_FALSE(vj_lf_list_find(&list, 12, &value), "should not find 12");
    
    vj_lf_list_destroy(&list);
}

TEST(lf_list_duplicate_insert) {
    VjLFList list;
    vj_lf_list_init(&list);
    
    ASSERT_TRUE(vj_lf_list_insert(&list, 10, 100), "insert 10");
    ASSERT_FALSE(vj_lf_list_insert(&list, 10, 200), "duplicate should fail");
    
    uint64_t value;
    vj_lf_list_find(&list, 10, &value);
    ASSERT_EQ(value, 100, "value should still be 100");
    
    vj_lf_list_destroy(&list);
}

TEST(lf_list_delete) {
    VjLFList list;
    vj_lf_list_init(&list);
    
    vj_lf_list_insert(&list, 10, 100);
    vj_lf_list_insert(&list, 20, 200);
    vj_lf_list_insert(&list, 30, 300);
    
    ASSERT_TRUE(vj_lf_list_delete(&list, 20), "delete 20");
    ASSERT_FALSE(vj_lf_list_contains(&list, 20), "should not contain 20");
    ASSERT_TRUE(vj_lf_list_contains(&list, 10), "should contain 10");
    ASSERT_TRUE(vj_lf_list_contains(&list, 30), "should contain 30");
    
    ASSERT_FALSE(vj_lf_list_delete(&list, 20), "delete again should fail");
    
    vj_lf_list_destroy(&list);
}

// ============================================================================
// Concurrent Map Tests
// ============================================================================

TEST(concurrent_map_init) {
    vj::ConcurrentMapGuard map(16);
    ASSERT_TRUE(map, "should init");
    ASSERT_EQ(map.size(), 0, "size should be 0");
}

TEST(concurrent_map_init_non_power_of_2) {
    VjConcurrentMap map;
    ASSERT_FALSE(vj_concurrent_map_init(&map, 15), "should fail for non-power-of-2");
}

TEST(concurrent_map_put_get) {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    ASSERT_TRUE(vj_concurrent_map_put(&map, 1, 100), "put 1");
    ASSERT_TRUE(vj_concurrent_map_put(&map, 2, 200), "put 2");
    ASSERT_TRUE(vj_concurrent_map_put(&map, 3, 300), "put 3");
    
    ASSERT_EQ(vj_concurrent_map_size(&map), 3, "size should be 3");
    
    uint64_t value;
    ASSERT_TRUE(vj_concurrent_map_get(&map, 1, &value), "get 1");
    ASSERT_EQ(value, 100, "value should be 100");
    
    ASSERT_TRUE(vj_concurrent_map_get(&map, 2, &value), "get 2");
    ASSERT_EQ(value, 200, "value should be 200");
    
    ASSERT_FALSE(vj_concurrent_map_get(&map, 99, &value), "should not find 99");
    
    vj_concurrent_map_destroy(&map);
}

TEST(concurrent_map_update) {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    vj_concurrent_map_put(&map, 1, 999);  // Update
    
    uint64_t value;
    vj_concurrent_map_get(&map, 1, &value);
    ASSERT_EQ(value, 999, "value should be updated to 999");
    ASSERT_EQ(vj_concurrent_map_size(&map), 1, "size should still be 1");
    
    vj_concurrent_map_destroy(&map);
}

TEST(concurrent_map_delete) {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    vj_concurrent_map_put(&map, 2, 200);
    
    ASSERT_TRUE(vj_concurrent_map_delete(&map, 1), "delete 1");
    ASSERT_FALSE(vj_concurrent_map_contains(&map, 1), "should not contain 1");
    ASSERT_TRUE(vj_concurrent_map_contains(&map, 2), "should contain 2");
    ASSERT_EQ(vj_concurrent_map_size(&map), 1, "size should be 1");
    
    ASSERT_FALSE(vj_concurrent_map_delete(&map, 1), "delete again should fail");
    
    vj_concurrent_map_destroy(&map);
}

TEST(concurrent_map_compare_and_set) {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    
    // Should succeed
    ASSERT_TRUE(vj_concurrent_map_compare_and_set(&map, 1, 100, 200), "CAS should succeed");
    
    uint64_t value;
    vj_concurrent_map_get(&map, 1, &value);
    ASSERT_EQ(value, 200, "value should be 200");
    
    // Should fail with wrong expected
    ASSERT_FALSE(vj_concurrent_map_compare_and_set(&map, 1, 100, 300), "CAS should fail");
    
    vj_concurrent_map_get(&map, 1, &value);
    ASSERT_EQ(value, 200, "value should still be 200");
    
    vj_concurrent_map_destroy(&map);
}

TEST(concurrent_map_get_or_put) {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    // First call inserts
    uint64_t result = vj_concurrent_map_get_or_put(&map, 1, 100);
    ASSERT_EQ(result, 100, "should return inserted value");
    
    // Second call returns existing
    result = vj_concurrent_map_get_or_put(&map, 1, 999);
    ASSERT_EQ(result, 100, "should return existing value");
    
    vj_concurrent_map_destroy(&map);
}

// ============================================================================
// Work-Stealing Deque Tests
// ============================================================================

TEST(ws_deque_init) {
    vj::WorkStealingDequeGuard deque(16);
    ASSERT_TRUE(deque, "should init");
    ASSERT_TRUE(vj_ws_deque_is_empty(deque.raw()), "should be empty");
    ASSERT_EQ(deque.size(), 0, "size should be 0");
}

TEST(ws_deque_push_pop) {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    ASSERT_TRUE(vj_ws_deque_push(&deque, 10), "push 10");
    ASSERT_TRUE(vj_ws_deque_push(&deque, 20), "push 20");
    ASSERT_TRUE(vj_ws_deque_push(&deque, 30), "push 30");
    
    ASSERT_EQ(vj_ws_deque_size(&deque), 3, "size should be 3");
    
    uint64_t value;
    ASSERT_TRUE(vj_ws_deque_pop(&deque, &value), "pop");
    ASSERT_EQ(value, 30, "should be 30 (LIFO from owner)");
    
    ASSERT_TRUE(vj_ws_deque_pop(&deque, &value), "pop");
    ASSERT_EQ(value, 20, "should be 20");
    
    vj_ws_deque_destroy(&deque);
}

TEST(ws_deque_steal) {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    vj_ws_deque_push(&deque, 10);
    vj_ws_deque_push(&deque, 20);
    vj_ws_deque_push(&deque, 30);
    
    uint64_t value;
    ASSERT_TRUE(vj_ws_deque_steal(&deque, &value), "steal");
    ASSERT_EQ(value, 10, "should be 10 (FIFO for thief)");
    
    ASSERT_TRUE(vj_ws_deque_steal(&deque, &value), "steal");
    ASSERT_EQ(value, 20, "should be 20");
    
    vj_ws_deque_destroy(&deque);
}

TEST(ws_deque_empty) {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    uint64_t value;
    ASSERT_FALSE(vj_ws_deque_pop(&deque, &value), "pop on empty should fail");
    ASSERT_FALSE(vj_ws_deque_steal(&deque, &value), "steal on empty should fail");
    
    vj_ws_deque_destroy(&deque);
}

TEST(ws_deque_full) {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 4);
    
    ASSERT_TRUE(vj_ws_deque_push(&deque, 1), "push 1");
    ASSERT_TRUE(vj_ws_deque_push(&deque, 2), "push 2");
    ASSERT_TRUE(vj_ws_deque_push(&deque, 3), "push 3");
    ASSERT_TRUE(vj_ws_deque_push(&deque, 4), "push 4");
    ASSERT_FALSE(vj_ws_deque_push(&deque, 5), "push should fail when full");
    
    vj_ws_deque_destroy(&deque);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST(is_power_of_2) {
    ASSERT_TRUE(vj_is_power_of_2(1), "1 is power of 2");
    ASSERT_TRUE(vj_is_power_of_2(2), "2 is power of 2");
    ASSERT_TRUE(vj_is_power_of_2(4), "4 is power of 2");
    ASSERT_TRUE(vj_is_power_of_2(16), "16 is power of 2");
    ASSERT_TRUE(vj_is_power_of_2(1024), "1024 is power of 2");
    
    ASSERT_FALSE(vj_is_power_of_2(0), "0 is not power of 2");
    ASSERT_FALSE(vj_is_power_of_2(3), "3 is not power of 2");
    ASSERT_FALSE(vj_is_power_of_2(15), "15 is not power of 2");
}

TEST(next_power_of_2) {
    ASSERT_EQ(vj_next_power_of_2(0), 1, "next_pow2(0) = 1");
    ASSERT_EQ(vj_next_power_of_2(1), 1, "next_pow2(1) = 1");
    ASSERT_EQ(vj_next_power_of_2(2), 2, "next_pow2(2) = 2");
    ASSERT_EQ(vj_next_power_of_2(3), 4, "next_pow2(3) = 4");
    ASSERT_EQ(vj_next_power_of_2(5), 8, "next_pow2(5) = 8");
    ASSERT_EQ(vj_next_power_of_2(15), 16, "next_pow2(15) = 16");
    ASSERT_EQ(vj_next_power_of_2(17), 32, "next_pow2(17) = 32");
}

// ============================================================================
// Main
// ============================================================================

static void run_lockfree_queue_stack_tests(void) {
    RUN_TEST(mpmc_queue_init);
    RUN_TEST(mpmc_queue_init_non_power_of_2);
    RUN_TEST(mpmc_queue_enqueue_dequeue);
    RUN_TEST(mpmc_queue_full);
    RUN_TEST(mpmc_queue_size);
    RUN_TEST(lf_stack_init);
    RUN_TEST(lf_stack_push_pop);
    RUN_TEST(lf_stack_empty_pop);
}

static void run_lockfree_list_map_tests(void) {
    RUN_TEST(lf_list_init);
    RUN_TEST(lf_list_insert_find);
    RUN_TEST(lf_list_duplicate_insert);
    RUN_TEST(lf_list_delete);
    RUN_TEST(concurrent_map_init);
    RUN_TEST(concurrent_map_init_non_power_of_2);
    RUN_TEST(concurrent_map_put_get);
    RUN_TEST(concurrent_map_update);
    RUN_TEST(concurrent_map_delete);
}

static void run_lockfree_deque_utility_tests(void) {
    RUN_TEST(concurrent_map_compare_and_set);
    RUN_TEST(concurrent_map_get_or_put);
    RUN_TEST(ws_deque_init);
    RUN_TEST(ws_deque_push_pop);
    RUN_TEST(ws_deque_steal);
    RUN_TEST(ws_deque_empty);
    RUN_TEST(ws_deque_full);
    RUN_TEST(is_power_of_2);
    RUN_TEST(next_power_of_2);
}

int main(void) {
    printf("\n");
    printf("================================================\n");
    printf("      VJ Language Lock-Free Data Structures\n");
    printf("================================================\n\n");

    run_lockfree_queue_stack_tests();
    run_lockfree_list_map_tests();
    run_lockfree_deque_utility_tests();
    
    printf("================================================\n");
    printf("                  Summary\n");
    printf("================================================\n");
    printf("  Tests run:    %d\n", tests_run);
    printf("  Tests passed: %d\n", tests_passed);
    printf("  Tests failed: %d\n", tests_failed);
    printf("================================================\n\n");
    
    return tests_failed > 0 ? 1 : 0;
}
