/**
 * @file test_collections.cpp
 * @brief Tests for collections library (List, Set, Map)
 */

#include <cstdint>
#include "doctest/doctest.h"
#include "vj/collections.hpp"
#include "vj/collections_view.hpp"
#include "vj/value.hpp"


#include <cstdio>

// ============================================================================
// List Tests
// ============================================================================

static void test_list_create(void) {
    vj::ListGuard list(vj_list_new(0));
    vj::ListView const view(list.get());
    REQUIRE_MESSAGE((list), "List creation failed");
    REQUIRE_MESSAGE((view.count() == 0), "New list should be empty");
    REQUIRE_MESSAGE((view.empty()), "New list should report empty");
}

static void test_list_push_pop(void) {
    VjList* list = vj_list_new(0);
    
    // Push values
    vj_list_push(list, vj_int_value(10));
    vj_list_push(list, vj_int_value(20));
    vj_list_push(list, vj_int_value(30));
    
    REQUIRE_MESSAGE((vj_list_count(list) == 3), "List should have 3 elements");
    REQUIRE_MESSAGE((!vj_list_is_empty(list)), "List should not be empty");
    
    // Pop values (LIFO)
    VjValue v = vj_list_pop(list);
    REQUIRE_MESSAGE((vj_is_int(v) && vj_as_int(v) == 30), "Pop should return 30");
    
    v = vj_list_pop(list);
    REQUIRE_MESSAGE((vj_is_int(v) && vj_as_int(v) == 20), "Pop should return 20");
    
    v = vj_list_pop(list);
    REQUIRE_MESSAGE((vj_is_int(v) && vj_as_int(v) == 10), "Pop should return 10");
    
    REQUIRE_MESSAGE((vj_list_is_empty(list)), "List should be empty after pops");
    
    // Pop from empty list
    v = vj_list_pop(list);
    REQUIRE_MESSAGE((vj_is_null(v)), "Pop from empty list should return null");
    
    vj_list_free(list);
}

static void test_list_get_set(void) {
    VjList* list = vj_list_new(0);
    
    vj_list_push(list, vj_int_value(100));
    vj_list_push(list, vj_int_value(200));
    vj_list_push(list, vj_int_value(300));
    
    // Get by index
    VjValue v = vj_list_get(list, 0);
    REQUIRE_MESSAGE((vj_as_int(v) == 100), "Get index 0 should return 100");
    
    v = vj_list_get(list, 1);
    REQUIRE_MESSAGE((vj_as_int(v) == 200), "Get index 1 should return 200");
    
    v = vj_list_get(list, 2);
    REQUIRE_MESSAGE((vj_as_int(v) == 300), "Get index 2 should return 300");
    
    // Negative indexing
    v = vj_list_get(list, -1);
    REQUIRE_MESSAGE((vj_as_int(v) == 300), "Get index -1 should return last element");
    
    v = vj_list_get(list, -2);
    REQUIRE_MESSAGE((vj_as_int(v) == 200), "Get index -2 should return second to last");
    
    // Out of bounds
    v = vj_list_get(list, 10);
    REQUIRE_MESSAGE((vj_is_null(v)), "Out of bounds should return null");
    
    // Set value
    bool const ok = vj_list_set(list, 1, vj_int_value(999));
    REQUIRE_MESSAGE((ok), "Set should succeed");
    
    v = vj_list_get(list, 1);
    REQUIRE_MESSAGE((vj_as_int(v) == 999), "Get after set should return new value");
    
    vj_list_free(list);
}

static void test_list_unshift_shift(void) {
    VjList* list = vj_list_new(0);
    
    vj_list_push(list, vj_int_value(2));
    vj_list_push(list, vj_int_value(3));
    
    // Unshift (add to front)
    vj_list_unshift(list, vj_int_value(1));
    vj_list_unshift(list, vj_int_value(0));
    
    REQUIRE_MESSAGE((vj_list_count(list) == 4), "List should have 4 elements");
    
    VjValue v = vj_list_get(list, 0);
    REQUIRE_MESSAGE((vj_as_int(v) == 0), "First element should be 0");
    
    // Shift (remove from front)
    v = vj_list_shift(list);
    REQUIRE_MESSAGE((vj_as_int(v) == 0), "Shift should return 0");
    
    v = vj_list_shift(list);
    REQUIRE_MESSAGE((vj_as_int(v) == 1), "Shift should return 1");
    
    REQUIRE_MESSAGE((vj_list_count(list) == 2), "List should have 2 elements");
    
    vj_list_free(list);
}

static void test_list_insert_remove(void) {
    VjList* list = vj_list_new(0);
    
    vj_list_push(list, vj_int_value(1));
    vj_list_push(list, vj_int_value(3));
    
    // Insert at index 1
    bool const ok = vj_list_insert(list, 1, vj_int_value(2));
    REQUIRE_MESSAGE((ok), "Insert should succeed");
    REQUIRE_MESSAGE((vj_list_count(list) == 3), "List should have 3 elements");
    
    VjValue v = vj_list_get(list, 1);
    REQUIRE_MESSAGE((vj_as_int(v) == 2), "Element at index 1 should be 2");
    
    // Remove at index 1
    v = vj_list_remove(list, 1);
    REQUIRE_MESSAGE((vj_as_int(v) == 2), "Removed element should be 2");
    REQUIRE_MESSAGE((vj_list_count(list) == 2), "List should have 2 elements");
    
    vj_list_free(list);
}

static void test_list_contains_index_of(void) {
    VjList* list = vj_list_new(0);
    
    vj_list_push(list, vj_int_value(10));
    vj_list_push(list, vj_int_value(20));
    vj_list_push(list, vj_int_value(30));
    
    REQUIRE_MESSAGE((vj_list_contains(list, vj_int_value(20))), "List should contain 20");
    REQUIRE_MESSAGE((!vj_list_contains(list, vj_int_value(25))), "List should not contain 25");
    
    int64_t idx = vj_list_index_of(list, vj_int_value(20));
    REQUIRE_MESSAGE((idx == 1), "Index of 20 should be 1");
    
    idx = vj_list_index_of(list, vj_int_value(99));
    REQUIRE_MESSAGE((idx == -1), "Index of non-existent should be -1");
    
    vj_list_free(list);
}

static void test_list_reverse(void) {
    VjList* list = vj_list_new(0);
    
    vj_list_push(list, vj_int_value(1));
    vj_list_push(list, vj_int_value(2));
    vj_list_push(list, vj_int_value(3));
    vj_list_push(list, vj_int_value(4));
    
    vj_list_reverse(list);
    
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(list, 0)) == 4), "First should be 4");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(list, 1)) == 3), "Second should be 3");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(list, 2)) == 2), "Third should be 2");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(list, 3)) == 1), "Fourth should be 1");
    
    vj_list_free(list);
}

static void test_list_clone_concat(void) {
    VjList* list1 = vj_list_new(0);
    vj_list_push(list1, vj_int_value(1));
    vj_list_push(list1, vj_int_value(2));
    
    VjList* list2 = vj_list_new(0);
    vj_list_push(list2, vj_int_value(3));
    vj_list_push(list2, vj_int_value(4));
    
    // Clone
    VjList* clone = vj_list_clone(list1);
    REQUIRE_MESSAGE((clone != nullptr), "Clone should not be null");
    REQUIRE_MESSAGE((vj_list_count(clone) == 2), "Clone should have 2 elements");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(clone, 0)) == 1), "Clone first should be 1");
    
    // Concat
    VjList* concat = vj_list_concat(list1, list2);
    REQUIRE_MESSAGE((concat != nullptr), "Concat should not be null");
    REQUIRE_MESSAGE((vj_list_count(concat) == 4), "Concat should have 4 elements");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(concat, 2)) == 3), "Concat[2] should be 3");
    
    vj_list_free(list1);
    vj_list_free(list2);
    vj_list_free(clone);
    vj_list_free(concat);
}

static void test_list_slice(void) {
    VjList* list = vj_list_new(0);
    for (int i = 0; i < 5; i++) {
        vj_list_push(list, vj_int_value(static_cast<int64_t>(i) * 10));
    }
    
    // Slice [1, 4)
    VjList* slice = vj_list_slice(list, 1, 4);
    REQUIRE_MESSAGE((slice != nullptr), "Slice should not be null");
    REQUIRE_MESSAGE((vj_list_count(slice) == 3), "Slice should have 3 elements");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(slice, 0)) == 10), "Slice[0] should be 10");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(slice, 2)) == 30), "Slice[2] should be 30");
    
    vj_list_free(list);
    vj_list_free(slice);
}

// ============================================================================
// Set Tests
// ============================================================================

static void test_set_create(void) {
    VjSet* set = vj_set_new();
    REQUIRE_MESSAGE((set != nullptr), "Set creation failed");
    REQUIRE_MESSAGE((vj_set_count(set) == 0), "New set should be empty");
    REQUIRE_MESSAGE((vj_set_is_empty(set)), "New set should report empty");
    vj_set_free(set);
}

static void test_set_add_contains(void) {
    VjSet* set = vj_set_new();
    
    // Add elements
    bool added = vj_set_add(set, vj_int_value(10));
    REQUIRE_MESSAGE((added), "First add should return true");
    
    added = vj_set_add(set, vj_int_value(20));
    REQUIRE_MESSAGE((added), "Second add should return true");
    
    // Duplicate add
    added = vj_set_add(set, vj_int_value(10));
    REQUIRE_MESSAGE((!added), "Duplicate add should return false");
    
    REQUIRE_MESSAGE((vj_set_count(set) == 2), "Set should have 2 elements");
    
    // Contains
    REQUIRE_MESSAGE((vj_set_contains(set, vj_int_value(10))), "Set should contain 10");
    REQUIRE_MESSAGE((vj_set_contains(set, vj_int_value(20))), "Set should contain 20");
    REQUIRE_MESSAGE((!vj_set_contains(set, vj_int_value(30))), "Set should not contain 30");
    
    vj_set_free(set);
}

static void test_set_remove(void) {
    VjSet* set = vj_set_new();
    
    vj_set_add(set, vj_int_value(10));
    vj_set_add(set, vj_int_value(20));
    vj_set_add(set, vj_int_value(30));
    
    REQUIRE_MESSAGE((vj_set_count(set) == 3), "Set should have 3 elements");
    
    bool removed = vj_set_remove(set, vj_int_value(20));
    REQUIRE_MESSAGE((removed), "Remove should return true");
    REQUIRE_MESSAGE((vj_set_count(set) == 2), "Set should have 2 elements");
    REQUIRE_MESSAGE((!vj_set_contains(set, vj_int_value(20))), "Set should not contain 20");
    
    // Remove non-existent
    removed = vj_set_remove(set, vj_int_value(99));
    REQUIRE_MESSAGE((!removed), "Remove non-existent should return false");
    
    vj_set_free(set);
}

static void test_set_operations(void) {
    VjSet* a = vj_set_new();
    vj_set_add(a, vj_int_value(1));
    vj_set_add(a, vj_int_value(2));
    vj_set_add(a, vj_int_value(3));
    
    VjSet* b = vj_set_new();
    vj_set_add(b, vj_int_value(2));
    vj_set_add(b, vj_int_value(3));
    vj_set_add(b, vj_int_value(4));
    
    // Union: {1, 2, 3, 4}
    VjSet* u = vj_set_union(a, b);
    REQUIRE_MESSAGE((vj_set_count(u) == 4), "Union should have 4 elements");
    REQUIRE_MESSAGE((vj_set_contains(u, vj_int_value(1))), "Union should contain 1");
    REQUIRE_MESSAGE((vj_set_contains(u, vj_int_value(4))), "Union should contain 4");
    
    // Intersection: {2, 3}
    VjSet* i = vj_set_intersection(a, b);
    REQUIRE_MESSAGE((vj_set_count(i) == 2), "Intersection should have 2 elements");
    REQUIRE_MESSAGE((vj_set_contains(i, vj_int_value(2))), "Intersection should contain 2");
    REQUIRE_MESSAGE((vj_set_contains(i, vj_int_value(3))), "Intersection should contain 3");
    REQUIRE_MESSAGE((!vj_set_contains(i, vj_int_value(1))), "Intersection should not contain 1");
    
    // Difference: a - b = {1}
    VjSet* d = vj_set_difference(a, b);
    REQUIRE_MESSAGE((vj_set_count(d) == 1), "Difference should have 1 element");
    REQUIRE_MESSAGE((vj_set_contains(d, vj_int_value(1))), "Difference should contain 1");
    
    vj_set_free(a);
    vj_set_free(b);
    vj_set_free(u);
    vj_set_free(i);
    vj_set_free(d);
}

static void test_set_to_list(void) {
    VjSet* set = vj_set_new();
    vj_set_add(set, vj_int_value(10));
    vj_set_add(set, vj_int_value(20));
    vj_set_add(set, vj_int_value(30));
    
    VjList* list = vj_set_to_list(set);
    REQUIRE_MESSAGE((list != nullptr), "To list should not return null");
    REQUIRE_MESSAGE((vj_list_count(list) == 3), "List should have 3 elements");
    
    // Verify all elements are present (order not guaranteed)
    REQUIRE_MESSAGE((vj_list_contains(list, vj_int_value(10))), "List should contain 10");
    REQUIRE_MESSAGE((vj_list_contains(list, vj_int_value(20))), "List should contain 20");
    REQUIRE_MESSAGE((vj_list_contains(list, vj_int_value(30))), "List should contain 30");
    
    vj_set_free(set);
    vj_list_free(list);
}

static void test_set_iteration_preserves_insertion_order(void) {
    VjSet* set = vj_set_new();
    vj_set_add(set, vj_int_value(30));
    vj_set_add(set, vj_int_value(10));
    vj_set_add(set, vj_int_value(20));
    vj_set_remove(set, vj_int_value(10));
    vj_set_add(set, vj_int_value(10));

    VjList* values = vj_set_to_list(set);
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(values, 0)) == 30), "Set order should retain first value");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(values, 1)) == 20), "Set order should skip removed value");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(values, 2)) == 10), "Set order should append reinserted value");

    vj_list_free(values);
    vj_set_free(set);
}

// ============================================================================
// Map Tests
// ============================================================================

static void test_map_create(void) {
    VjMap* map = vj_map_new();
    REQUIRE_MESSAGE((map != nullptr), "Map creation failed");
    REQUIRE_MESSAGE((vj_map_count(map) == 0), "New map should be empty");
    REQUIRE_MESSAGE((vj_map_is_empty(map)), "New map should report empty");
    vj_map_free(map);
}

static void assert_map_initial_values(VjMap* map) {
    // Set key-value pairs
    bool is_new = vj_map_set(map, vj_string_value("name"), vj_string_value("Alice"));
    REQUIRE_MESSAGE((is_new), "First set should return true");
    
    is_new = vj_map_set(map, vj_string_value("age"), vj_int_value(30));
    REQUIRE_MESSAGE((is_new), "Second set should return true");
    
    REQUIRE_MESSAGE((vj_map_count(map) == 2), "Map should have 2 entries");
}

static void assert_map_lookup_values(VjMap* map) {
    // Get values
    bool found;
    VjValue v = vj_map_get(map, vj_string_value("name"), &found);
    REQUIRE_MESSAGE((found), "Name should be found");
    REQUIRE_MESSAGE((vj_is_string(v)), "Name should be a string");
    
    v = vj_map_get(map, vj_string_value("age"), &found);
    REQUIRE_MESSAGE((found), "Age should be found");
    REQUIRE_MESSAGE((vj_as_int(v) == 30), "Age should be 30");
    
    // Get non-existent
    v = vj_map_get(map, vj_string_value("missing"), &found);
    REQUIRE_MESSAGE((!found), "Missing key should not be found");
    REQUIRE_MESSAGE((vj_is_null(v)), "Missing key should return null");
}

static void assert_map_update_value(VjMap* map) {
    // Update existing key
    bool const is_new = vj_map_set(map, vj_string_value("age"), vj_int_value(31));
    REQUIRE_MESSAGE((!is_new), "Update should return false");
    REQUIRE_MESSAGE((vj_map_count(map) == 2), "Map should still have 2 entries");
    
    bool found = false;
    VjValue const v = vj_map_get(map, vj_string_value("age"), &found);
    REQUIRE_MESSAGE((vj_as_int(v) == 31), "Age should be updated to 31");
}

static void test_map_set_get(void) {
    VjMap* map = vj_map_new();
    assert_map_initial_values(map);
    assert_map_lookup_values(map);
    assert_map_update_value(map);
    
    vj_map_free(map);
}

static void test_map_has_delete(void) {
    VjMap* map = vj_map_new();
    
    vj_map_set(map, vj_int_value(1), vj_string_value("one"));
    vj_map_set(map, vj_int_value(2), vj_string_value("two"));
    vj_map_set(map, vj_int_value(3), vj_string_value("three"));
    
    REQUIRE_MESSAGE((vj_map_has(map, vj_int_value(2))), "Map should have key 2");
    REQUIRE_MESSAGE((!vj_map_has(map, vj_int_value(4))), "Map should not have key 4");
    
    // Delete
    bool deleted = vj_map_delete(map, vj_int_value(2));
    REQUIRE_MESSAGE((deleted), "Delete should return true");
    REQUIRE_MESSAGE((vj_map_count(map) == 2), "Map should have 2 entries");
    REQUIRE_MESSAGE((!vj_map_has(map, vj_int_value(2))), "Map should not have key 2");
    
    // Delete non-existent
    deleted = vj_map_delete(map, vj_int_value(99));
    REQUIRE_MESSAGE((!deleted), "Delete non-existent should return false");
    
    vj_map_free(map);
}

static void test_map_keys_values(void) {
    VjMap* map = vj_map_new();
    
    vj_map_set(map, vj_int_value(1), vj_int_value(10));
    vj_map_set(map, vj_int_value(2), vj_int_value(20));
    vj_map_set(map, vj_int_value(3), vj_int_value(30));
    
    // Get keys
    VjList* keys = vj_map_keys(map);
    REQUIRE_MESSAGE((keys != nullptr), "Keys should not be null");
    REQUIRE_MESSAGE((vj_list_count(keys) == 3), "Keys should have 3 elements");
    REQUIRE_MESSAGE((vj_list_contains(keys, vj_int_value(1))), "Keys should contain 1");
    REQUIRE_MESSAGE((vj_list_contains(keys, vj_int_value(2))), "Keys should contain 2");
    REQUIRE_MESSAGE((vj_list_contains(keys, vj_int_value(3))), "Keys should contain 3");
    
    // Get values
    VjList* values = vj_map_values(map);
    REQUIRE_MESSAGE((values != nullptr), "Values should not be null");
    REQUIRE_MESSAGE((vj_list_count(values) == 3), "Values should have 3 elements");
    REQUIRE_MESSAGE((vj_list_contains(values, vj_int_value(10))), "Values should contain 10");
    REQUIRE_MESSAGE((vj_list_contains(values, vj_int_value(20))), "Values should contain 20");
    REQUIRE_MESSAGE((vj_list_contains(values, vj_int_value(30))), "Values should contain 30");
    
    vj_map_free(map);
    vj_list_free(keys);
    vj_list_free(values);
}

static void test_map_clear(void) {
    VjMap* map = vj_map_new();
    
    vj_map_set(map, vj_int_value(1), vj_int_value(10));
    vj_map_set(map, vj_int_value(2), vj_int_value(20));
    
    REQUIRE_MESSAGE((vj_map_count(map) == 2), "Map should have 2 entries");
    
    vj_map_clear(map);
    
    REQUIRE_MESSAGE((vj_map_count(map) == 0), "Map should be empty after clear");
    REQUIRE_MESSAGE((vj_map_is_empty(map)), "Map should report empty");
    REQUIRE_MESSAGE((!vj_map_has(map, vj_int_value(1))), "Map should not have key 1");
    
    vj_map_free(map);
}

static void test_map_many_entries(void) {
    VjMap* map = vj_map_new();
    
    // Add many entries to trigger resize
    for (int i = 0; i < 100; i++) {
        vj_map_set(map, vj_int_value(i), vj_int_value(static_cast<int64_t>(i) * 10));
    }
    
    REQUIRE_MESSAGE((vj_map_count(map) == 100), "Map should have 100 entries");
    
    // Verify all entries
    bool found;
    for (int i = 0; i < 100; i++) {
        VjValue const v = vj_map_get(map, vj_int_value(i), &found);
        REQUIRE_MESSAGE((found), "Key should be found");
        REQUIRE_MESSAGE((vj_as_int(v) == static_cast<int64_t>(i) * 10), "Value should match");
    }
    
    vj_map_free(map);
}

static void test_map_iteration_preserves_insertion_order(void) {
    VjMap* map = vj_map_new();
    vj_map_set(map, vj_int_value(30), vj_int_value(300));
    vj_map_set(map, vj_int_value(10), vj_int_value(100));
    vj_map_set(map, vj_int_value(20), vj_int_value(200));
    vj_map_delete(map, vj_int_value(10));
    vj_map_set(map, vj_int_value(10), vj_int_value(101));

    VjList* keys = vj_map_keys(map);
    VjList* values = vj_map_values(map);
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(keys, 0)) == 30), "Map order should retain first key");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(keys, 1)) == 20), "Map order should skip removed key");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(keys, 2)) == 10), "Map order should append reinserted key");
    REQUIRE_MESSAGE((vj_as_int(vj_list_get(values, 2)) == 101), "Map values should follow key order");

    vj_list_free(keys);
    vj_list_free(values);
    vj_map_free(map);
}



TEST_CASE("collections: list create") {
    test_list_create();
}

TEST_CASE("collections: list push pop") {
    test_list_push_pop();
}

TEST_CASE("collections: list get set") {
    test_list_get_set();
}

TEST_CASE("collections: list unshift shift") {
    test_list_unshift_shift();
}

TEST_CASE("collections: list insert remove") {
    test_list_insert_remove();
}

TEST_CASE("collections: list contains index of") {
    test_list_contains_index_of();
}

TEST_CASE("collections: list reverse") {
    test_list_reverse();
}

TEST_CASE("collections: list clone concat") {
    test_list_clone_concat();
}

TEST_CASE("collections: list slice") {
    test_list_slice();
}

TEST_CASE("collections: set create") {
    test_set_create();
}

TEST_CASE("collections: set add contains") {
    test_set_add_contains();
}

TEST_CASE("collections: set remove") {
    test_set_remove();
}

TEST_CASE("collections: set operations") {
    test_set_operations();
}

TEST_CASE("collections: set to list") {
    test_set_to_list();
}

TEST_CASE("collections: set iteration preserves insertion order") {
    test_set_iteration_preserves_insertion_order();
}

TEST_CASE("collections: map create") {
    test_map_create();
}

TEST_CASE("collections: map set get") {
    test_map_set_get();
}

TEST_CASE("collections: map has delete") {
    test_map_has_delete();
}

TEST_CASE("collections: map keys values") {
    test_map_keys_values();
}

TEST_CASE("collections: map clear") {
    test_map_clear();
}

TEST_CASE("collections: map many entries") {
    test_map_many_entries();
}

TEST_CASE("collections: map iteration preserves insertion order") {
    test_map_iteration_preserves_insertion_order();
}
