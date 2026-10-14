// Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
// VJ Language C++ source-layer root cause in src/utils/hashtable.cpp and hashtable.hpp
// first; only edit this file when the exported bridge contract itself is broken.
// Compatibility-maintained only: keep this bridge synchronized with the
// canonical owner when ABI forwarding changes, but do not land primary
// behavior fixes here.

#include "vj/utils/hashtable.hpp"
#include "vj/hashtable.hpp"
#include <cstddef>
#include <cstdint>

uint32_t hash_string(const char* str) {
    return vj::utils::hash_string_impl(str);
}

HashTable* hashtable_create(size_t initial_capacity) {
    return vj::utils::hashtable_create_impl(initial_capacity);
}

void hashtable_destroy(HashTable* table) {
    vj::utils::hashtable_destroy_impl(table);
}

bool hashtable_set(HashTable* table, const char* key, void* value) {
    return vj::utils::hashtable_set_impl(table, key, value);
}

void* hashtable_get(const HashTable* table, const char* key) {
    return vj::utils::hashtable_get_impl(table, key);
}

bool hashtable_has(const HashTable* table, const char* key) {
    return vj::utils::hashtable_has_impl(table, key);
}

bool hashtable_remove(HashTable* table, const char* key) {
    return vj::utils::hashtable_remove_impl(table, key);
}

size_t hashtable_size(const HashTable* table) {
    return vj::utils::hashtable_size_impl(table);
}

bool hashtable_is_empty(const HashTable* table) {
    return vj::utils::hashtable_is_empty_impl(table);
}

void hashtable_clear(HashTable* table) {
    vj::utils::hashtable_clear_impl(table);
}

void hashtable_foreach(const HashTable* table, HashTableIterator* iter, void* userdata) {
    vj::utils::hashtable_foreach_impl(table, iter, userdata);
}
