/**
 * @file test_lockfree.cpp
 * @brief Tests for lock-free data structures
 */

#include "doctest/doctest.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/lockfree.hpp"
#include "vj/lockfree_view.hpp"


// ============================================================================
// MPMC Queue Tests
// ============================================================================

TEST_CASE("mpmc queue init") {
    vj::MpmcQueueGuard queue(16);
    REQUIRE_MESSAGE((queue), "should init");
    REQUIRE_MESSAGE((queue.view().empty()), "should be empty");
    REQUIRE_MESSAGE((!(vj_mpmc_queue_is_full(queue.raw()))), "should not be full");
}

TEST_CASE("mpmc queue init non power of 2") {
    VjMPMCQueue queue;
    REQUIRE_MESSAGE((!(vj_mpmc_queue_init(&queue, 15))), "should fail for non-power-of-2");
}

TEST_CASE("mpmc queue enqueue dequeue") {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 16);
    
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 42)), "should enqueue");
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 43)), "should enqueue");
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_mpmc_queue_dequeue(&queue, &value)), "should dequeue");
    REQUIRE_MESSAGE(((value) == (42)), "should be 42");
    
    REQUIRE_MESSAGE((vj_mpmc_queue_dequeue(&queue, &value)), "should dequeue");
    REQUIRE_MESSAGE(((value) == (43)), "should be 43");
    
    REQUIRE_MESSAGE((!(vj_mpmc_queue_dequeue(&queue, &value))), "should fail on empty");
    
    vj_mpmc_queue_destroy(&queue);
}

TEST_CASE("mpmc queue full") {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 4);
    
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 1)), "enqueue 1");
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 2)), "enqueue 2");
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 3)), "enqueue 3");
    REQUIRE_MESSAGE((vj_mpmc_queue_enqueue(&queue, 4)), "enqueue 4");
    REQUIRE_MESSAGE((!(vj_mpmc_queue_enqueue(&queue, 5))), "should fail when full");
    
    REQUIRE_MESSAGE((vj_mpmc_queue_is_full(&queue)), "should be full");
    
    uint64_t v;
    vj_mpmc_queue_dequeue(&queue, &v);
    REQUIRE_MESSAGE((!(vj_mpmc_queue_is_full(&queue))), "should not be full after dequeue");
    
    vj_mpmc_queue_destroy(&queue);
}

TEST_CASE("mpmc queue size") {
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 16);
    
    REQUIRE_MESSAGE(((vj_mpmc_queue_size(&queue)) == (0)), "size should be 0");
    
    vj_mpmc_queue_enqueue(&queue, 1);
    vj_mpmc_queue_enqueue(&queue, 2);
    REQUIRE_MESSAGE(((vj_mpmc_queue_size(&queue)) == (2)), "size should be 2");
    
    uint64_t v;
    vj_mpmc_queue_dequeue(&queue, &v);
    REQUIRE_MESSAGE(((vj_mpmc_queue_size(&queue)) == (1)), "size should be 1");
    
    vj_mpmc_queue_destroy(&queue);
}

// ============================================================================
// Lock-Free Stack Tests
// ============================================================================

TEST_CASE("lf stack init") {
    vj::LockFreeStackGuard stack;
    REQUIRE_MESSAGE((stack), "should init");
    REQUIRE_MESSAGE((vj_lf_stack_is_empty(stack.raw())), "should be empty");
    REQUIRE_MESSAGE(((stack.size()) == (0)), "size should be 0");
}

TEST_CASE("lf stack push pop") {
    VjLFStack stack;
    vj_lf_stack_init(&stack);
    
    REQUIRE_MESSAGE((vj_lf_stack_push(&stack, 10)), "push 10");
    REQUIRE_MESSAGE((vj_lf_stack_push(&stack, 20)), "push 20");
    REQUIRE_MESSAGE((vj_lf_stack_push(&stack, 30)), "push 30");
    
    REQUIRE_MESSAGE(((vj_lf_stack_size(&stack)) == (3)), "size should be 3");
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_lf_stack_pop(&stack, &value)), "pop");
    REQUIRE_MESSAGE(((value) == (30)), "should be 30 (LIFO)");
    
    REQUIRE_MESSAGE((vj_lf_stack_pop(&stack, &value)), "pop");
    REQUIRE_MESSAGE(((value) == (20)), "should be 20");
    
    REQUIRE_MESSAGE((vj_lf_stack_pop(&stack, &value)), "pop");
    REQUIRE_MESSAGE(((value) == (10)), "should be 10");
    
    REQUIRE_MESSAGE((!(vj_lf_stack_pop(&stack, &value))), "should fail on empty");
    
    vj_lf_stack_destroy(&stack);
}

TEST_CASE("lf stack empty pop") {
    VjLFStack stack;
    vj_lf_stack_init(&stack);
    
    uint64_t value;
    REQUIRE_MESSAGE((!(vj_lf_stack_pop(&stack, &value))), "pop on empty should fail");
    
    vj_lf_stack_destroy(&stack);
}

// ============================================================================
// Lock-Free List Tests
// ============================================================================

TEST_CASE("lf list init") {
    vj::LockFreeListGuard list;
    REQUIRE_MESSAGE((list), "should init");
    REQUIRE_MESSAGE(((list.size()) == (0)), "size should be 0");
}

TEST_CASE("lf list insert find") {
    VjLFList list;
    vj_lf_list_init(&list);
    
    REQUIRE_MESSAGE((vj_lf_list_insert(&list, 10, 100)), "insert 10");
    REQUIRE_MESSAGE((vj_lf_list_insert(&list, 20, 200)), "insert 20");
    REQUIRE_MESSAGE((vj_lf_list_insert(&list, 15, 150)), "insert 15");
    
    REQUIRE_MESSAGE(((vj_lf_list_size(&list)) == (3)), "size should be 3");
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_lf_list_find(&list, 10, &value)), "find 10");
    REQUIRE_MESSAGE(((value) == (100)), "value should be 100");
    
    REQUIRE_MESSAGE((vj_lf_list_find(&list, 15, &value)), "find 15");
    REQUIRE_MESSAGE(((value) == (150)), "value should be 150");
    
    REQUIRE_MESSAGE((!(vj_lf_list_find(&list, 12, &value))), "should not find 12");
    
    vj_lf_list_destroy(&list);
}

TEST_CASE("lf list duplicate insert") {
    VjLFList list;
    vj_lf_list_init(&list);
    
    REQUIRE_MESSAGE((vj_lf_list_insert(&list, 10, 100)), "insert 10");
    REQUIRE_MESSAGE((!(vj_lf_list_insert(&list, 10, 200))), "duplicate should fail");
    
    uint64_t value;
    vj_lf_list_find(&list, 10, &value);
    REQUIRE_MESSAGE(((value) == (100)), "value should still be 100");
    
    vj_lf_list_destroy(&list);
}

TEST_CASE("lf list delete") {
    VjLFList list;
    vj_lf_list_init(&list);
    
    vj_lf_list_insert(&list, 10, 100);
    vj_lf_list_insert(&list, 20, 200);
    vj_lf_list_insert(&list, 30, 300);
    
    REQUIRE_MESSAGE((vj_lf_list_delete(&list, 20)), "delete 20");
    REQUIRE_MESSAGE((!(vj_lf_list_contains(&list, 20))), "should not contain 20");
    REQUIRE_MESSAGE((vj_lf_list_contains(&list, 10)), "should contain 10");
    REQUIRE_MESSAGE((vj_lf_list_contains(&list, 30)), "should contain 30");
    
    REQUIRE_MESSAGE((!(vj_lf_list_delete(&list, 20))), "delete again should fail");
    
    vj_lf_list_destroy(&list);
}

// ============================================================================
// Concurrent Map Tests
// ============================================================================

TEST_CASE("concurrent map init") {
    vj::ConcurrentMapGuard map(16);
    REQUIRE_MESSAGE((map), "should init");
    REQUIRE_MESSAGE(((map.size()) == (0)), "size should be 0");
}

TEST_CASE("concurrent map init non power of 2") {
    VjConcurrentMap map;
    REQUIRE_MESSAGE((!(vj_concurrent_map_init(&map, 15))), "should fail for non-power-of-2");
}

TEST_CASE("concurrent map put get") {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    REQUIRE_MESSAGE((vj_concurrent_map_put(&map, 1, 100)), "put 1");
    REQUIRE_MESSAGE((vj_concurrent_map_put(&map, 2, 200)), "put 2");
    REQUIRE_MESSAGE((vj_concurrent_map_put(&map, 3, 300)), "put 3");
    
    REQUIRE_MESSAGE(((vj_concurrent_map_size(&map)) == (3)), "size should be 3");
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_concurrent_map_get(&map, 1, &value)), "get 1");
    REQUIRE_MESSAGE(((value) == (100)), "value should be 100");
    
    REQUIRE_MESSAGE((vj_concurrent_map_get(&map, 2, &value)), "get 2");
    REQUIRE_MESSAGE(((value) == (200)), "value should be 200");
    
    REQUIRE_MESSAGE((!(vj_concurrent_map_get(&map, 99, &value))), "should not find 99");
    
    vj_concurrent_map_destroy(&map);
}

TEST_CASE("concurrent map update") {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    vj_concurrent_map_put(&map, 1, 999);  // Update
    
    uint64_t value;
    vj_concurrent_map_get(&map, 1, &value);
    REQUIRE_MESSAGE(((value) == (999)), "value should be updated to 999");
    REQUIRE_MESSAGE(((vj_concurrent_map_size(&map)) == (1)), "size should still be 1");
    
    vj_concurrent_map_destroy(&map);
}

TEST_CASE("concurrent map delete") {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    vj_concurrent_map_put(&map, 2, 200);
    
    REQUIRE_MESSAGE((vj_concurrent_map_delete(&map, 1)), "delete 1");
    REQUIRE_MESSAGE((!(vj_concurrent_map_contains(&map, 1))), "should not contain 1");
    REQUIRE_MESSAGE((vj_concurrent_map_contains(&map, 2)), "should contain 2");
    REQUIRE_MESSAGE(((vj_concurrent_map_size(&map)) == (1)), "size should be 1");
    
    REQUIRE_MESSAGE((!(vj_concurrent_map_delete(&map, 1))), "delete again should fail");
    
    vj_concurrent_map_destroy(&map);
}

TEST_CASE("concurrent map compare and set") {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    vj_concurrent_map_put(&map, 1, 100);
    
    // Should succeed
    REQUIRE_MESSAGE((vj_concurrent_map_compare_and_set(&map, 1, 100, 200)), "CAS should succeed");
    
    uint64_t value;
    vj_concurrent_map_get(&map, 1, &value);
    REQUIRE_MESSAGE(((value) == (200)), "value should be 200");
    
    // Should fail with wrong expected
    REQUIRE_MESSAGE((!(vj_concurrent_map_compare_and_set(&map, 1, 100, 300))), "CAS should fail");
    
    vj_concurrent_map_get(&map, 1, &value);
    REQUIRE_MESSAGE(((value) == (200)), "value should still be 200");
    
    vj_concurrent_map_destroy(&map);
}

TEST_CASE("concurrent map get or put") {
    VjConcurrentMap map;
    vj_concurrent_map_init(&map, 16);
    
    // First call inserts
    uint64_t result = vj_concurrent_map_get_or_put(&map, 1, 100);
    REQUIRE_MESSAGE(((result) == (100)), "should return inserted value");
    
    // Second call returns existing
    result = vj_concurrent_map_get_or_put(&map, 1, 999);
    REQUIRE_MESSAGE(((result) == (100)), "should return existing value");
    
    vj_concurrent_map_destroy(&map);
}

// ============================================================================
// Work-Stealing Deque Tests
// ============================================================================

TEST_CASE("ws deque init") {
    vj::WorkStealingDequeGuard deque(16);
    REQUIRE_MESSAGE((deque), "should init");
    REQUIRE_MESSAGE((vj_ws_deque_is_empty(deque.raw())), "should be empty");
    REQUIRE_MESSAGE(((deque.size()) == (0)), "size should be 0");
}

TEST_CASE("ws deque push pop") {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 10)), "push 10");
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 20)), "push 20");
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 30)), "push 30");
    
    REQUIRE_MESSAGE(((vj_ws_deque_size(&deque)) == (3)), "size should be 3");
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_ws_deque_pop(&deque, &value)), "pop");
    REQUIRE_MESSAGE(((value) == (30)), "should be 30 (LIFO from owner)");
    
    REQUIRE_MESSAGE((vj_ws_deque_pop(&deque, &value)), "pop");
    REQUIRE_MESSAGE(((value) == (20)), "should be 20");
    
    vj_ws_deque_destroy(&deque);
}

TEST_CASE("ws deque steal") {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    vj_ws_deque_push(&deque, 10);
    vj_ws_deque_push(&deque, 20);
    vj_ws_deque_push(&deque, 30);
    
    uint64_t value;
    REQUIRE_MESSAGE((vj_ws_deque_steal(&deque, &value)), "steal");
    REQUIRE_MESSAGE(((value) == (10)), "should be 10 (FIFO for thief)");
    
    REQUIRE_MESSAGE((vj_ws_deque_steal(&deque, &value)), "steal");
    REQUIRE_MESSAGE(((value) == (20)), "should be 20");
    
    vj_ws_deque_destroy(&deque);
}

TEST_CASE("ws deque empty") {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 16);
    
    uint64_t value;
    REQUIRE_MESSAGE((!(vj_ws_deque_pop(&deque, &value))), "pop on empty should fail");
    REQUIRE_MESSAGE((!(vj_ws_deque_steal(&deque, &value))), "steal on empty should fail");
    
    vj_ws_deque_destroy(&deque);
}

TEST_CASE("ws deque full") {
    VjWorkStealingDeque deque;
    vj_ws_deque_init(&deque, 4);
    
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 1)), "push 1");
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 2)), "push 2");
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 3)), "push 3");
    REQUIRE_MESSAGE((vj_ws_deque_push(&deque, 4)), "push 4");
    REQUIRE_MESSAGE((!(vj_ws_deque_push(&deque, 5))), "push should fail when full");
    
    vj_ws_deque_destroy(&deque);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("is power of 2") {
    REQUIRE_MESSAGE((vj_is_power_of_2(1)), "1 is power of 2");
    REQUIRE_MESSAGE((vj_is_power_of_2(2)), "2 is power of 2");
    REQUIRE_MESSAGE((vj_is_power_of_2(4)), "4 is power of 2");
    REQUIRE_MESSAGE((vj_is_power_of_2(16)), "16 is power of 2");
    REQUIRE_MESSAGE((vj_is_power_of_2(1024)), "1024 is power of 2");
    
    REQUIRE_MESSAGE((!(vj_is_power_of_2(0))), "0 is not power of 2");
    REQUIRE_MESSAGE((!(vj_is_power_of_2(3))), "3 is not power of 2");
    REQUIRE_MESSAGE((!(vj_is_power_of_2(15))), "15 is not power of 2");
}

TEST_CASE("next power of 2") {
    REQUIRE_MESSAGE(((vj_next_power_of_2(0)) == (1)), "next_pow2(0) = 1");
    REQUIRE_MESSAGE(((vj_next_power_of_2(1)) == (1)), "next_pow2(1) = 1");
    REQUIRE_MESSAGE(((vj_next_power_of_2(2)) == (2)), "next_pow2(2) = 2");
    REQUIRE_MESSAGE(((vj_next_power_of_2(3)) == (4)), "next_pow2(3) = 4");
    REQUIRE_MESSAGE(((vj_next_power_of_2(5)) == (8)), "next_pow2(5) = 8");
    REQUIRE_MESSAGE(((vj_next_power_of_2(15)) == (16)), "next_pow2(15) = 16");
    REQUIRE_MESSAGE(((vj_next_power_of_2(17)) == (32)), "next_pow2(17) = 32");
}

// ============================================================================
