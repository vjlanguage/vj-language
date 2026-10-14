#pragma once

#include "vj/collections.hpp"

namespace vj::collections {

uint32_t vj_value_hash_impl(VjValue value);
VjList* vj_list_new_impl(size_t initial_capacity);
void vj_list_free_impl(VjList* list);
size_t vj_list_count_impl(const VjList* list);
bool vj_list_is_empty_impl(const VjList* list);
VjValue vj_list_get_impl(const VjList* list, int64_t index);
bool vj_list_set_impl(VjList* list, int64_t index, VjValue value);
void vj_list_push_impl(VjList* list, VjValue value);
VjValue vj_list_pop_impl(VjList* list);
void vj_list_unshift_impl(VjList* list, VjValue value);
VjValue vj_list_shift_impl(VjList* list);
bool vj_list_insert_impl(VjList* list, size_t index, VjValue value);
VjValue vj_list_remove_impl(VjList* list, size_t index);
int64_t vj_list_index_of_impl(const VjList* list, VjValue value);
bool vj_list_contains_impl(const VjList* list, VjValue value);
void vj_list_reverse_impl(VjList* list);
void vj_list_clear_impl(VjList* list);
VjList* vj_list_clone_impl(const VjList* list);
VjList* vj_list_concat_impl(const VjList* a, const VjList* b);
VjList* vj_list_slice_impl(const VjList* list, int64_t start, int64_t end);

VjSet* vj_set_new_impl(void);
void vj_set_free_impl(VjSet* set);
size_t vj_set_count_impl(const VjSet* set);
bool vj_set_is_empty_impl(const VjSet* set);
bool vj_set_add_impl(VjSet* set, VjValue value);
bool vj_set_remove_impl(VjSet* set, VjValue value);
bool vj_set_contains_impl(const VjSet* set, VjValue value);
void vj_set_clear_impl(VjSet* set);
VjSet* vj_set_union_impl(const VjSet* a, const VjSet* b);
VjSet* vj_set_intersection_impl(const VjSet* a, const VjSet* b);
VjSet* vj_set_difference_impl(const VjSet* a, const VjSet* b);
VjList* vj_set_to_list_impl(const VjSet* set);

VjMap* vj_map_new_impl(void);
void vj_map_free_impl(VjMap* map);
size_t vj_map_count_impl(const VjMap* map);
bool vj_map_is_empty_impl(const VjMap* map);
bool vj_map_set_impl(VjMap* map, VjValue key, VjValue value);
VjValue vj_map_get_impl(const VjMap* map, VjValue key, bool* found);
bool vj_map_has_impl(const VjMap* map, VjValue key);
bool vj_map_delete_impl(VjMap* map, VjValue key);
void vj_map_clear_impl(VjMap* map);
VjList* vj_map_keys_impl(const VjMap* map);
VjList* vj_map_values_impl(const VjMap* map);
VjList* vj_map_entries_impl(const VjMap* map);

} // namespace vj::collections
