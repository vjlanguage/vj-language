#include "../test.h"
#include "vj/hashtable.hpp"
#include "vj/hashtable_view.hpp"

#include <cstdio>
#include <cstring>

static void test_hashtable_create(void) {
    HashTable* table = hashtable_create(0);
    TEST_ASSERT(table != nullptr, "hashtable_create should not return nullptr");
    TEST_ASSERT(hashtable_is_empty(table), "new hashtable should be empty");
    TEST_ASSERT(hashtable_size(table) == 0, "new hashtable size should be 0");
    hashtable_destroy(table);
}

static void test_hashtable_set_get(void) {
    HashTable* table = hashtable_create(0);

    int a = 42;
    int b = 100;
    int c = 200;

    hashtable_set(table, "foo", &a);
    hashtable_set(table, "bar", &b);
    hashtable_set(table, "baz", &c);
    
    TEST_ASSERT(hashtable_size(table) == 3, "size should be 3");
    TEST_ASSERT(hashtable_get(table, "foo") == &a, "should get a");
    TEST_ASSERT(hashtable_get(table, "bar") == &b, "should get b");
    TEST_ASSERT(hashtable_get(table, "baz") == &c, "should get c");
    
    hashtable_destroy(table);
}

static void test_hashtable_has(void) {
    HashTable* table = hashtable_create(0);
    
    int a = 1;
    hashtable_set(table, "exists", &a);
    
    TEST_ASSERT(hashtable_has(table, "exists"), "should have 'exists'");
    TEST_ASSERT(!hashtable_has(table, "nothere"), "should not have 'nothere'");
    
    hashtable_destroy(table);
}

static void test_hashtable_update(void) {
    HashTable* table = hashtable_create(0);

    int a = 10;
    int b = 20;

    hashtable_set(table, "key", &a);
    TEST_ASSERT(hashtable_get(table, "key") == &a, "should get a");
    
    hashtable_set(table, "key", &b);
    TEST_ASSERT(hashtable_get(table, "key") == &b, "should get b after update");
    TEST_ASSERT(hashtable_size(table) == 1, "size should still be 1");
    
    hashtable_destroy(table);
}

static void test_hashtable_remove(void) {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    
    TEST_ASSERT(hashtable_size(table) == 2, "size should be 2");

    bool const removed = hashtable_remove(table, "a");
    TEST_ASSERT(removed, "remove should return true");
    TEST_ASSERT(hashtable_size(table) == 1, "size should be 1");
    TEST_ASSERT(!hashtable_has(table, "a"), "should not have 'a'");
    TEST_ASSERT(hashtable_has(table, "b"), "should still have 'b'");
    
    hashtable_destroy(table);
}

static void test_hashtable_clear(void) {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    int c = 3;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    hashtable_set(table, "c", &c);
    
    TEST_ASSERT(hashtable_size(table) == 3, "size should be 3");
    
    hashtable_clear(table);
    TEST_ASSERT(hashtable_is_empty(table), "should be empty after clear");
    TEST_ASSERT(hashtable_size(table) == 0, "size should be 0");
    
    hashtable_destroy(table);
}

static void test_hashtable_collision(void) {
    HashTable* table = hashtable_create(4); // Small capacity to force collisions
    
    int values[10];
    for (int i = 0; i < 10; i++) {
        values[i] = i * 10;
        char key[16];
        snprintf(key, sizeof(key), "key%d", i);
        hashtable_set(table, key, &values[i]);
    }
    
    TEST_ASSERT(hashtable_size(table) == 10, "size should be 10");
    
    for (int i = 0; i < 10; i++) {
        char key[16];
        snprintf(key, sizeof(key), "key%d", i);
        int const* val = (int*)hashtable_get(table, key);
        TEST_ASSERT(val != nullptr && *val == i * 10, "should get correct value");
    }
    
    hashtable_destroy(table);
}

static int foreach_count = 0;
static void count_iterator(const char* key, void* value, void* userdata) {
    (void)key;
    (void)value;
    (void)userdata;
    foreach_count++;
}

static void test_hashtable_foreach(void) {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    int c = 3;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    hashtable_set(table, "c", &c);
    
    foreach_count = 0;
    hashtable_foreach(table, count_iterator, nullptr);
    
    TEST_ASSERT(foreach_count == 3, "foreach should visit 3 entries");
    
    hashtable_destroy(table);
}

static void test_hashtable_cpp20_view_and_guard(void) {
    vj::HashTableGuard owner(hashtable_create(4));
    TEST_ASSERT(owner.get() != nullptr, "C++20 owner should hold a table");

    vj::HashTableView view(owner.get());
    int answer = 42;
    TEST_ASSERT(view.set("answer", &answer), "typed set should succeed");
    TEST_ASSERT(view.get<int>("answer") == &answer, "typed get should preserve pointer");
    const char key_bytes[] = {'s', 'l', 'i', 'c', 'e'};
    std::string_view non_terminated_key(key_bytes, sizeof(key_bytes));
    TEST_ASSERT(view.set(non_terminated_key, &answer),
                "typed set should accept a non-terminated string view");
    TEST_ASSERT(view.get<int>(non_terminated_key) == &answer,
                "typed get should accept a non-terminated string view");

    int visited = 0;
    view.for_each<int>([&visited](std::string_view key, int* value) {
        if (key == "answer" && value && *value == 42) {
            ++visited;
        }
    });
    TEST_ASSERT(visited == 1, "typed visitor should see the inserted value");
}

static void run_hashtable_basic_tests(void) {
    TEST_RUN(test_hashtable_create);
    TEST_RUN(test_hashtable_set_get);
    TEST_RUN(test_hashtable_has);
    TEST_RUN(test_hashtable_update);
}

static void run_hashtable_collection_tests(void) {
    TEST_RUN(test_hashtable_remove);
    TEST_RUN(test_hashtable_clear);
    TEST_RUN(test_hashtable_collision);
    TEST_RUN(test_hashtable_foreach);
    TEST_RUN(test_hashtable_cpp20_view_and_guard);
}

int main(void) {
    TEST_BEGIN();
    run_hashtable_basic_tests();
    run_hashtable_collection_tests();
    
    TEST_END();
}
