#include "doctest/doctest.h"
#include "vj/hashtable.hpp"
#include "vj/hashtable_view.hpp"

#include <cstdio>
#include <cstring>

TEST_CASE("hashtable_create") {
    HashTable* table = hashtable_create(0);
    REQUIRE(table != nullptr);
    REQUIRE(hashtable_is_empty(table));
    REQUIRE(hashtable_size(table) == 0);
    hashtable_destroy(table);
}

TEST_CASE("hashtable_set_get") {
    HashTable* table = hashtable_create(0);

    int a = 42;
    int b = 100;
    int c = 200;

    hashtable_set(table, "foo", &a);
    hashtable_set(table, "bar", &b);
    hashtable_set(table, "baz", &c);
    
    REQUIRE(hashtable_size(table) == 3);
    REQUIRE(hashtable_get(table, "foo") == &a);
    REQUIRE(hashtable_get(table, "bar") == &b);
    REQUIRE(hashtable_get(table, "baz") == &c);
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_has") {
    HashTable* table = hashtable_create(0);
    
    int a = 1;
    hashtable_set(table, "exists", &a);
    
    REQUIRE(hashtable_has(table, "exists"));
    REQUIRE(!hashtable_has(table, "nothere"));
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_update") {
    HashTable* table = hashtable_create(0);

    int a = 10;
    int b = 20;

    hashtable_set(table, "key", &a);
    REQUIRE(hashtable_get(table, "key") == &a);
    
    hashtable_set(table, "key", &b);
    REQUIRE(hashtable_get(table, "key") == &b);
    REQUIRE(hashtable_size(table) == 1);
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_remove") {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    
    REQUIRE(hashtable_size(table) == 2);

    bool const removed = hashtable_remove(table, "a");
    REQUIRE(removed);
    REQUIRE(hashtable_size(table) == 1);
    REQUIRE(!hashtable_has(table, "a"));
    REQUIRE(hashtable_has(table, "b"));
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_clear") {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    int c = 3;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    hashtable_set(table, "c", &c);
    
    REQUIRE(hashtable_size(table) == 3);
    
    hashtable_clear(table);
    REQUIRE(hashtable_is_empty(table));
    REQUIRE(hashtable_size(table) == 0);
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_collision") {
    HashTable* table = hashtable_create(4); // Small capacity to force collisions
    
    int values[10];
    for (int i = 0; i < 10; i++) {
        values[i] = i * 10;
        char key[16];
        snprintf(key, sizeof(key), "key%d", i);
        hashtable_set(table, key, &values[i]);
    }
    
    REQUIRE(hashtable_size(table) == 10);
    
    for (int i = 0; i < 10; i++) {
        char key[16];
        snprintf(key, sizeof(key), "key%d", i);
        int const* val = (int*)hashtable_get(table, key);
        REQUIRE(static_cast<bool>(val != nullptr && *val == i * 10));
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

TEST_CASE("hashtable_foreach") {
    HashTable* table = hashtable_create(0);

    int a = 1;
    int b = 2;
    int c = 3;
    hashtable_set(table, "a", &a);
    hashtable_set(table, "b", &b);
    hashtable_set(table, "c", &c);
    
    foreach_count = 0;
    hashtable_foreach(table, count_iterator, nullptr);
    
    REQUIRE(foreach_count == 3);
    
    hashtable_destroy(table);
}

TEST_CASE("hashtable_cpp20_view_and_guard") {
    vj::HashTableGuard owner(hashtable_create(4));
    REQUIRE(owner.get() != nullptr);

    vj::HashTableView view(owner.get());
    int answer = 42;
    REQUIRE(view.set("answer", &answer));
    REQUIRE(view.get<int>("answer") == &answer);
    const char key_bytes[] = {'s', 'l', 'i', 'c', 'e'};
    std::string_view non_terminated_key(key_bytes, sizeof(key_bytes));
    REQUIRE(view.set(non_terminated_key, &answer));
    REQUIRE(view.get<int>(non_terminated_key) == &answer);

    int visited = 0;
    view.for_each<int>([&visited](std::string_view key, int* value) {
        if (key == "answer" && value && *value == 42) {
            ++visited;
        }
    });
    REQUIRE(visited == 1);
}

