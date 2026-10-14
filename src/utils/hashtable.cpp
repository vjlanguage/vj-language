/**
 * @file hashtable.cpp
 * @brief C++20 hashtable implementation layer (no direct C ABI exports)
 *
 * C ABI wrappers are implemented in hashtable_interop.cpp.
 */

#include "vj/utils/hashtable.hpp"

#include "vj_alloc.hpp"

#include <cassert>
#include <cstdlib>
#include <string>

#ifdef VJ_USE_ABSEIL
#include "absl/container/flat_hash_map.h"
#else
#include <unordered_map>
#endif

namespace vj::utils {

#ifdef VJ_USE_ABSEIL
using StringPointerMapStorage = absl::flat_hash_map<std::string, void*>;
#else
using StringPointerMapStorage = std::unordered_map<std::string, void*>;
#endif

class StringPointerMap {
   public:
    explicit StringPointerMap(size_t initial_capacity) {
        if (initial_capacity == 0) {
            initial_capacity = 16;
        }
        map_.max_load_factor(0.75F);
        map_.reserve(initial_capacity);
    }

    bool set(const char* key, void* value) {
        map_[key] = value;
        return true;
    }

    void* get(const char* key) const {
        const auto it = map_.find(key);
        return it != map_.end() ? it->second : nullptr;
    }

    bool has(const char* key) const {
        return map_.contains(key);
    }

    bool remove(const char* key) {
        const auto it = map_.find(key);
        if (it == map_.end()) {
            return false;
        }
        map_.erase(it);
        return true;
    }

    [[nodiscard]] size_t size() const {
        return map_.size();
    }

    [[nodiscard]] bool empty() const {
        return map_.empty();
    }

    void clear() {
        map_.clear();
    }

    void foreach(HashTableIterator* iter, void* userdata) const {
        if (!iter) {
            return;
        }
        for (const auto& [key, value] : map_) {
            iter(key.c_str(), value, userdata);
        }
    }

    void foreach(const HashTableVisitor& visitor) const {
        if (!visitor) {
            return;
        }
        for (const auto& [key, value] : map_) {
            visitor(key.c_str(), value);
        }
    }

    void sync_legacy_header(HashTable* header) const {
        header->size = map_.size();
        header->capacity = map_.bucket_count();
        header->buckets = nullptr;
    }

   private:
    StringPointerMapStorage map_;
};

namespace {

StringPointerMap* storage(HashTable* table) {
    return reinterpret_cast<StringPointerMap*>(table + 1);
}

const StringPointerMap* storage(const HashTable* table) {
    return reinterpret_cast<const StringPointerMap*>(table + 1);
}

}  // namespace

StringPointerMap* hashtable_storage(HashTable* table) {
    return storage(table);
}

const StringPointerMap* hashtable_storage(const HashTable* table) {
    return storage(table);
}

uint32_t hash_string_impl(const char* str) {
    constexpr uint32_t fnv_offset = 2166136261U;
    constexpr uint32_t fnv_prime = 16777619U;
    uint32_t hash = fnv_offset;
    for (const char* p = str; *p; ++p) {
        hash ^= static_cast<uint32_t>(static_cast<unsigned char>(*p));
        hash *= fnv_prime;
    }
    return hash;
}

HashTable* hashtable_create_impl(size_t initial_capacity) {
    if (initial_capacity == 0) {
        initial_capacity = 16;
    }

    void* raw = vj_heap_alloc(sizeof(HashTable) + sizeof(StringPointerMap));
    if (!raw) {
        return nullptr;
    }

    HashTable* table = static_cast<HashTable*>(raw);
    new (storage(table)) StringPointerMap(initial_capacity);
    table->buckets = nullptr;
    table->capacity = initial_capacity;
    table->size = 0;
    return table;
}

void hashtable_destroy_impl(HashTable* table) {
    if (!table) {
        return;
    }
    storage(table)->~StringPointerMap();
    vj_heap_free(table);
}

bool hashtable_set_impl(HashTable* table, const char* key, void* value) {
    assert(table != nullptr);
    assert(key != nullptr);
    StringPointerMap* backing = storage(table);
    backing->set(key, value);
    backing->sync_legacy_header(table);
    return true;
}

void* hashtable_get_impl(const HashTable* table, const char* key) {
    assert(table != nullptr);
    assert(key != nullptr);
    return storage(table)->get(key);
}

bool hashtable_has_impl(const HashTable* table, const char* key) {
    if (!table || !key) {
        return false;
    }
    return storage(table)->has(key);
}

bool hashtable_remove_impl(HashTable* table, const char* key) {
    assert(table != nullptr);
    assert(key != nullptr);
    StringPointerMap* backing = storage(table);
    if (!backing->remove(key)) {
        return false;
    }
    backing->sync_legacy_header(table);
    return true;
}

size_t hashtable_size_impl(const HashTable* table) {
    return table ? storage(table)->size() : 0;
}

bool hashtable_is_empty_impl(const HashTable* table) {
    return table ? storage(table)->empty() : true;
}

void hashtable_clear_impl(HashTable* table) {
    if (!table) {
        return;
    }
    StringPointerMap* backing = storage(table);
    backing->clear();
    backing->sync_legacy_header(table);
}

void hashtable_foreach_impl(const HashTable* table, HashTableIterator* iter, void* userdata) {
    if (!table || !iter) {
        return;
    }
    storage(table)->foreach(iter, userdata);
}

void hashtable_foreach_impl(const HashTable* table, const HashTableVisitor& visitor) {
    if (!table || !visitor) {
        return;
    }
    storage(table)->foreach(visitor);
}

}  // namespace vj::utils
