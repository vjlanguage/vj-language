/**
 * @file lockfree_interop.cpp
 * @brief C ABI bridge for lock-free data structures.
 */
#include "vj/runtime/lockfree_impl.hpp"

#include "vj/lockfree.hpp"

bool vj_mpmc_queue_init(VjMPMCQueue* queue, size_t capacity) {
    return vj::runtime::mpmc_queue_init_impl(queue, capacity);
}

void vj_mpmc_queue_destroy(VjMPMCQueue* queue) {
    vj::runtime::mpmc_queue_destroy_impl(queue);
}

bool vj_mpmc_queue_enqueue(VjMPMCQueue* queue, uint64_t value) {
    return vj::runtime::mpmc_queue_enqueue_impl(queue, value);
}

bool vj_mpmc_queue_dequeue(VjMPMCQueue* queue, uint64_t* out_value) {
    return vj::runtime::mpmc_queue_dequeue_impl(queue, out_value);
}

bool vj_mpmc_queue_is_empty(const VjMPMCQueue* queue) {
    return vj::runtime::mpmc_queue_is_empty_impl(queue);
}

bool vj_mpmc_queue_is_full(const VjMPMCQueue* queue) {
    return vj::runtime::mpmc_queue_is_full_impl(queue);
}

size_t vj_mpmc_queue_size(const VjMPMCQueue* queue) {
    return vj::runtime::mpmc_queue_size_impl(queue);
}

void vj_lf_stack_init(VjLFStack* stack) {
    vj::runtime::lf_stack_init_impl(stack);
}

void vj_lf_stack_destroy(VjLFStack* stack) {
    vj::runtime::lf_stack_destroy_impl(stack);
}

bool vj_lf_stack_push(VjLFStack* stack, uint64_t value) {
    return vj::runtime::lf_stack_push_impl(stack, value);
}

bool vj_lf_stack_pop(VjLFStack* stack, uint64_t* out_value) {
    return vj::runtime::lf_stack_pop_impl(stack, out_value);
}

bool vj_lf_stack_is_empty(const VjLFStack* stack) {
    return vj::runtime::lf_stack_is_empty_impl(stack);
}

size_t vj_lf_stack_size(const VjLFStack* stack) {
    return vj::runtime::lf_stack_size_impl(stack);
}

bool vj_lf_list_init(VjLFList* list) {
    return vj::runtime::lf_list_init_impl(list);
}

void vj_lf_list_destroy(VjLFList* list) {
    vj::runtime::lf_list_destroy_impl(list);
}

bool vj_lf_list_insert(VjLFList* list, uint64_t key, uint64_t value) {
    return vj::runtime::lf_list_insert_impl(list, key, value);
}

bool vj_lf_list_find(VjLFList* list, uint64_t key, uint64_t* out_value) {
    return vj::runtime::lf_list_find_impl(list, key, out_value);
}

bool vj_lf_list_delete(VjLFList* list, uint64_t key) {
    return vj::runtime::lf_list_delete_impl(list, key);
}

bool vj_lf_list_contains(VjLFList* list, uint64_t key) {
    return vj::runtime::lf_list_contains_impl(list, key);
}

size_t vj_lf_list_size(const VjLFList* list) {
    return vj::runtime::lf_list_size_impl(list);
}

bool vj_concurrent_map_init(VjConcurrentMap* map, size_t num_buckets) {
    return vj::runtime::concurrent_map_init_impl(map, num_buckets);
}

void vj_concurrent_map_destroy(VjConcurrentMap* map) {
    vj::runtime::concurrent_map_destroy_impl(map);
}

bool vj_concurrent_map_put(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    return vj::runtime::concurrent_map_put_impl(map, key, value);
}

bool vj_concurrent_map_get(VjConcurrentMap* map, uint64_t key, uint64_t* out_value) {
    return vj::runtime::concurrent_map_get_impl(map, key, out_value);
}

bool vj_concurrent_map_delete(VjConcurrentMap* map, uint64_t key) {
    return vj::runtime::concurrent_map_delete_impl(map, key);
}

bool vj_concurrent_map_contains(VjConcurrentMap* map, uint64_t key) {
    return vj::runtime::concurrent_map_contains_impl(map, key);
}

size_t vj_concurrent_map_size(const VjConcurrentMap* map) {
    return vj::runtime::concurrent_map_size_impl(map);
}

bool vj_concurrent_map_compare_and_set(VjConcurrentMap* map, uint64_t key,
                                       uint64_t expected, uint64_t new_value) {
    return vj::runtime::concurrent_map_compare_and_set_impl(map, key, expected, new_value);
}

uint64_t vj_concurrent_map_get_or_put(VjConcurrentMap* map, uint64_t key, uint64_t value) {
    return vj::runtime::concurrent_map_get_or_put_impl(map, key, value);
}

bool vj_ws_deque_init(VjWorkStealingDeque* deque, size_t capacity) {
    return vj::runtime::ws_deque_init_impl(deque, capacity);
}

void vj_ws_deque_destroy(VjWorkStealingDeque* deque) {
    vj::runtime::ws_deque_destroy_impl(deque);
}

bool vj_ws_deque_push(VjWorkStealingDeque* deque, uint64_t value) {
    return vj::runtime::ws_deque_push_impl(deque, value);
}

bool vj_ws_deque_pop(VjWorkStealingDeque* deque, uint64_t* out_value) {
    return vj::runtime::ws_deque_pop_impl(deque, out_value);
}

bool vj_ws_deque_steal(VjWorkStealingDeque* deque, uint64_t* out_value) {
    return vj::runtime::ws_deque_steal_impl(deque, out_value);
}

bool vj_ws_deque_is_empty(const VjWorkStealingDeque* deque) {
    return vj::runtime::ws_deque_is_empty_impl(deque);
}

size_t vj_ws_deque_size(const VjWorkStealingDeque* deque) {
    return vj::runtime::ws_deque_size_impl(deque);
}
