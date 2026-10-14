#include "vj/collections.hpp"
#include "vj/collections_impl.hpp"

uint32_t vj_value_hash(VjValue value) { return vj::collections::vj_value_hash_impl(value); }
VjList* vj_list_new(size_t n) { return vj::collections::vj_list_new_impl(n); }
void vj_list_free(VjList* v) { vj::collections::vj_list_free_impl(v); }
size_t vj_list_count(const VjList* v) { return vj::collections::vj_list_count_impl(v); }
bool vj_list_is_empty(const VjList* v) { return vj::collections::vj_list_is_empty_impl(v); }
VjValue vj_list_get(const VjList* v, int64_t i) { return vj::collections::vj_list_get_impl(v, i); }
bool vj_list_set(VjList* v, int64_t i, VjValue x) { return vj::collections::vj_list_set_impl(v, i, x); }
void vj_list_push(VjList* v, VjValue x) { vj::collections::vj_list_push_impl(v, x); }
VjValue vj_list_pop(VjList* v) { return vj::collections::vj_list_pop_impl(v); }
void vj_list_unshift(VjList* v, VjValue x) { vj::collections::vj_list_unshift_impl(v, x); }
VjValue vj_list_shift(VjList* v) { return vj::collections::vj_list_shift_impl(v); }
bool vj_list_insert(VjList* v, size_t i, VjValue x) { return vj::collections::vj_list_insert_impl(v, i, x); }
VjValue vj_list_remove(VjList* v, size_t i) { return vj::collections::vj_list_remove_impl(v, i); }
int64_t vj_list_index_of(const VjList* v, VjValue x) { return vj::collections::vj_list_index_of_impl(v, x); }
bool vj_list_contains(const VjList* v, VjValue x) { return vj::collections::vj_list_contains_impl(v, x); }
void vj_list_reverse(VjList* v) { vj::collections::vj_list_reverse_impl(v); }
void vj_list_clear(VjList* v) { vj::collections::vj_list_clear_impl(v); }
VjList* vj_list_clone(const VjList* v) { return vj::collections::vj_list_clone_impl(v); }
VjList* vj_list_concat(const VjList* a, const VjList* b) { return vj::collections::vj_list_concat_impl(a, b); }
VjList* vj_list_slice(const VjList* v, int64_t s, int64_t e) { return vj::collections::vj_list_slice_impl(v, s, e); }

VjSet* vj_set_new(void) { return vj::collections::vj_set_new_impl(); }
void vj_set_free(VjSet* v) { vj::collections::vj_set_free_impl(v); }
size_t vj_set_count(const VjSet* v) { return vj::collections::vj_set_count_impl(v); }
bool vj_set_is_empty(const VjSet* v) { return vj::collections::vj_set_is_empty_impl(v); }
bool vj_set_add(VjSet* v, VjValue x) { return vj::collections::vj_set_add_impl(v, x); }
bool vj_set_remove(VjSet* v, VjValue x) { return vj::collections::vj_set_remove_impl(v, x); }
bool vj_set_contains(const VjSet* v, VjValue x) { return vj::collections::vj_set_contains_impl(v, x); }
void vj_set_clear(VjSet* v) { vj::collections::vj_set_clear_impl(v); }
VjSet* vj_set_union(const VjSet* a, const VjSet* b) { return vj::collections::vj_set_union_impl(a, b); }
VjSet* vj_set_intersection(const VjSet* a, const VjSet* b) { return vj::collections::vj_set_intersection_impl(a, b); }
VjSet* vj_set_difference(const VjSet* a, const VjSet* b) { return vj::collections::vj_set_difference_impl(a, b); }
VjList* vj_set_to_list(const VjSet* v) { return vj::collections::vj_set_to_list_impl(v); }

VjMap* vj_map_new(void) { return vj::collections::vj_map_new_impl(); }
void vj_map_free(VjMap* v) { vj::collections::vj_map_free_impl(v); }
size_t vj_map_count(const VjMap* v) { return vj::collections::vj_map_count_impl(v); }
bool vj_map_is_empty(const VjMap* v) { return vj::collections::vj_map_is_empty_impl(v); }
bool vj_map_set(VjMap* v, VjValue k, VjValue x) { return vj::collections::vj_map_set_impl(v, k, x); }
VjValue vj_map_get(const VjMap* v, VjValue k, bool* f) { return vj::collections::vj_map_get_impl(v, k, f); }
bool vj_map_has(const VjMap* v, VjValue k) { return vj::collections::vj_map_has_impl(v, k); }
bool vj_map_delete(VjMap* v, VjValue k) { return vj::collections::vj_map_delete_impl(v, k); }
void vj_map_clear(VjMap* v) { vj::collections::vj_map_clear_impl(v); }
VjList* vj_map_keys(const VjMap* v) { return vj::collections::vj_map_keys_impl(v); }
VjList* vj_map_values(const VjMap* v) { return vj::collections::vj_map_values_impl(v); }
VjList* vj_map_entries(const VjMap* v) { return vj::collections::vj_map_entries_impl(v); }
