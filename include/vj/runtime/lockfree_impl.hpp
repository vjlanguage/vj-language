#pragma once
/** @file lockfree_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/lockfree.hpp"
namespace vj::runtime {
bool mpmc_queue_init_impl(VjMPMCQueue* queue, size_t capacity);
void mpmc_queue_destroy_impl(VjMPMCQueue* queue);
bool mpmc_queue_enqueue_impl(VjMPMCQueue* queue, uint64_t value);
bool mpmc_queue_dequeue_impl(VjMPMCQueue* queue, uint64_t* out_value);
bool mpmc_queue_is_empty_impl(const VjMPMCQueue* queue);
bool mpmc_queue_is_full_impl(const VjMPMCQueue* queue);
size_t mpmc_queue_size_impl(const VjMPMCQueue* queue);
void lf_stack_init_impl(VjLFStack* stack);
void lf_stack_destroy_impl(VjLFStack* stack);
bool lf_stack_push_impl(VjLFStack* stack, uint64_t value);
bool lf_stack_pop_impl(VjLFStack* stack, uint64_t* out_value);
bool lf_stack_is_empty_impl(const VjLFStack* stack);
size_t lf_stack_size_impl(const VjLFStack* stack);
bool lf_list_init_impl(VjLFList* list);
void lf_list_destroy_impl(VjLFList* list);
bool lf_list_insert_impl(VjLFList* list, uint64_t key, uint64_t value);
bool lf_list_find_impl(VjLFList* list, uint64_t key, uint64_t* out_value);
bool lf_list_delete_impl(VjLFList* list, uint64_t key);
bool lf_list_contains_impl(VjLFList* list, uint64_t key);
size_t lf_list_size_impl(const VjLFList* list);
bool concurrent_map_init_impl(VjConcurrentMap* map, size_t num_buckets);
void concurrent_map_destroy_impl(VjConcurrentMap* map);
bool concurrent_map_put_impl(VjConcurrentMap* map, uint64_t key, uint64_t value);
bool concurrent_map_get_impl(VjConcurrentMap* map, uint64_t key, uint64_t* out_value);
bool concurrent_map_delete_impl(VjConcurrentMap* map, uint64_t key);
bool concurrent_map_contains_impl(VjConcurrentMap* map, uint64_t key);
size_t concurrent_map_size_impl(const VjConcurrentMap* map);
bool concurrent_map_compare_and_set_impl(VjConcurrentMap* map, uint64_t key,
                                       uint64_t expected, uint64_t new_value);
uint64_t concurrent_map_get_or_put_impl(VjConcurrentMap* map, uint64_t key, uint64_t value);
bool ws_deque_init_impl(VjWorkStealingDeque* deque, size_t capacity);
void ws_deque_destroy_impl(VjWorkStealingDeque* deque);
bool ws_deque_push_impl(VjWorkStealingDeque* deque, uint64_t value);
bool ws_deque_pop_impl(VjWorkStealingDeque* deque, uint64_t* out_value);
bool ws_deque_steal_impl(VjWorkStealingDeque* deque, uint64_t* out_value);
bool ws_deque_is_empty_impl(const VjWorkStealingDeque* deque);
size_t ws_deque_size_impl(const VjWorkStealingDeque* deque);
}  // namespace vj::runtime
