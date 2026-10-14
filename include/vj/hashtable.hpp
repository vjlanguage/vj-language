/**
 * @file hashtable.h
 * @brief Hash table implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides a hash table (dictionary) implementation using
 * string keys and void pointer values. It uses separate chaining for
 * collision resolution.
 * 
 * @par Hash Algorithm:
 * Uses FNV-1a (Fowler-Noll-Vo) hash function for good distribution.
 * 
 * @par Example:
 * @code
 * HashTable* table = hashtable_create(16);
 * hashtable_set(table, "key", value);
 * void* result = hashtable_get(table, "key");
 * hashtable_destroy(table);
 * @endcode
 * 
 * @see symbol_table.h for compiler symbol management
 */

#ifndef VJ_HASHTABLE_HPP
#define VJ_HASHTABLE_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Hash table entry (node in the chain)
 * 
 * Each entry stores a key-value pair and a pointer to
 * the next entry in case of hash collisions.
 */
struct HashEntry {
    const char* key;         /**< String key (not owned by entry) */
    void* value;             /**< Associated value */
    struct HashEntry* next;  /**< Next entry in chain (for collisions) */
};

/**
 * @brief Hash table structure
 * 
 * Uses an array of buckets with separate chaining.
 * Automatically resizes when load factor exceeds threshold.
 */
struct HashTable {
    HashEntry** buckets;  /**< Array of bucket pointers */
    size_t capacity;      /**< Number of buckets */
    size_t size;          /**< Number of entries */
};

/*
 * Ownership (B2-MEM-01):
 * - `hashtable_create` returns a caller-owned handle; `hashtable_destroy` is required.
 * - Key strings passed to set/remove/has are borrowed; the table stores its own copy.
 * - Values are non-owning `void*`; the table never frees pointees.
 * - `buckets` is not populated by the C++ backing store; use the public API only.
 */

/**
 * @defgroup HashTableAPI Hash Table API
 * @brief Public interface for hash table operations
 * @{
 */

/**
 * @brief Create a new hash table
 * 
 * @param initial_capacity Initial number of buckets
 * @return Pointer to new HashTable, or NULL on failure
 */
HashTable* hashtable_create(size_t initial_capacity);

/**
 * @brief Destroy a hash table and free its memory
 * 
 * @param table Pointer to the hash table to destroy
 * @note Does not free keys or values
 */
void hashtable_destroy(HashTable* table);

/**
 * @brief Insert or update a key-value pair
 * 
 * @param table Pointer to the hash table
 * @param key String key to insert
 * @param value Value to associate with the key
 * @return true on success, false on allocation failure
 */
bool hashtable_set(HashTable* table, const char* key, void* value);

/**
 * @brief Retrieve a value by key
 * 
 * @param table Pointer to the hash table
 * @param key Key to look up
 * @return Associated value, or NULL if not found
 */
void* hashtable_get(const HashTable* table, const char* key);

/**
 * @brief Check if a key exists in the table
 * 
 * @param table Pointer to the hash table
 * @param key Key to check
 * @return true if key exists, false otherwise
 */
bool hashtable_has(const HashTable* table, const char* key);

/**
 * @brief Remove a key-value pair from the table
 * 
 * @param table Pointer to the hash table
 * @param key Key to remove
 * @return true if key was found and removed, false otherwise
 */
bool hashtable_remove(HashTable* table, const char* key);

/**
 * @brief Get the number of entries in the table
 * 
 * @param table Pointer to the hash table
 * @return Number of key-value pairs
 */
size_t hashtable_size(const HashTable* table);

/**
 * @brief Check if the table is empty
 * 
 * @param table Pointer to the hash table
 * @return true if empty, false otherwise
 */
bool hashtable_is_empty(const HashTable* table);

/**
 * @brief Remove all entries from the table
 * 
 * @param table Pointer to the hash table
 */
void hashtable_clear(HashTable* table);

/**
 * @brief Function pointer type for iteration callback
 * 
 * @param key Current entry's key
 * @param value Current entry's value
 * @param userdata User-provided context data
 */
using HashTableIterator = void(const char* key, void* value, void* userdata);

/**
 * @brief Iterate over all entries in the table
 * 
 * @param table Pointer to the hash table
 * @param iter Callback function for each entry
 * @param userdata Context data passed to callback
 */
void hashtable_foreach(const HashTable* table, HashTableIterator* iter, void* userdata);

/**
 * @brief Compute hash value for a string
 * 
 * Uses the FNV-1a algorithm for good distribution.
 * 
 * @param str String to hash
 * @return 32-bit hash value
 */
uint32_t hash_string(const char* str);

/** @} */ // end of HashTableAPI group


#endif // VJ_HASHTABLE_H
