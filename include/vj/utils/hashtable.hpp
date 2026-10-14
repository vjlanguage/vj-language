#pragma once
/**
 * @file hashtable.hpp
 * @brief C++20 hash table implementation hooks.
 *
 * @namespace vj::utils
 * @see hashtable_interop.cpp
 */

#include "vj/hashtable.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace vj::utils {

using HashTableVisitor = std::function<void(const char* key, void* value)>;

/** Typed C++ backing store for the legacy `HashTable` C header. */
class StringPointerMap;

StringPointerMap* hashtable_storage(HashTable* table);
const StringPointerMap* hashtable_storage(const HashTable* table);

uint32_t hash_string_impl(const char* str);
HashTable* hashtable_create_impl(size_t initial_capacity);
void hashtable_destroy_impl(HashTable* table);
bool hashtable_set_impl(HashTable* table, const char* key, void* value);
void* hashtable_get_impl(const HashTable* table, const char* key);
bool hashtable_has_impl(const HashTable* table, const char* key);
bool hashtable_remove_impl(HashTable* table, const char* key);
size_t hashtable_size_impl(const HashTable* table);
bool hashtable_is_empty_impl(const HashTable* table);
void hashtable_clear_impl(HashTable* table);
void hashtable_foreach_impl(const HashTable* table, HashTableIterator* iter, void* userdata);
void hashtable_foreach_impl(const HashTable* table, const HashTableVisitor& visitor);

}  // namespace vj::utils
