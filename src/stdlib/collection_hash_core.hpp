#pragma once

#include "vj/collections.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace vj::collections::detail {

struct HashAllocator {
    void* context;
    void* (*calloc_fn)(void* context, size_t count, size_t size);
    void* (*realloc_fn)(void* context, void* ptr, size_t size);
    void (*free_fn)(void* context, void* ptr);
};

enum class HashMutationResult : uint8_t {
    Inserted,
    Existing,
    AllocationFailure,
    CapacityOverflow,
    InvalidStorage,
};

template <typename Entry>
struct HashStorageView {
    Entry** entries;
    size_t* count;
    size_t* capacity;
    size_t* tombstones;
    VjValue** insertion_order;
    size_t* insertion_count;
    size_t* insertion_capacity;
};

template <typename Entry>
struct HashLookupView {
    const Entry* entries;
    const size_t* count;
    const size_t* capacity;
};

struct SetEntryPolicy {
    static VjValue key(const VjSetEntry& entry) { return entry.key; }
    static uint32_t hash(const VjSetEntry& entry) { return entry.hash; }
    static bool occupied(const VjSetEntry& entry) { return entry.occupied; }
    static bool deleted(const VjSetEntry& entry) { return entry.deleted; }
    static void initialize(VjSetEntry& entry, VjValue key, VjValue,
                           uint32_t hash_value) {
        entry.key = key;
        entry.hash = hash_value;
        entry.occupied = true;
        entry.deleted = false;
    }
    static void replace(VjSetEntry&, VjValue) {}
};

struct MapEntryPolicy {
    static VjValue key(const VjMapEntry& entry) { return entry.key; }
    static uint32_t hash(const VjMapEntry& entry) { return entry.hash; }
    static bool occupied(const VjMapEntry& entry) { return entry.occupied; }
    static bool deleted(const VjMapEntry& entry) { return entry.deleted; }
    static void initialize(VjMapEntry& entry, VjValue key, VjValue value,
                           uint32_t hash_value) {
        entry.key = key;
        entry.value = value;
        entry.hash = hash_value;
        entry.occupied = true;
        entry.deleted = false;
    }
    static void replace(VjMapEntry& entry, VjValue value) {
        entry.value = value;
    }
};

template <typename Entry, typename Policy>
static Entry* find_entry(Entry* entries, size_t capacity, VjValue key,
                         uint32_t hash_value) {
    if (!entries || capacity == 0 || (capacity & (capacity - 1)) != 0) {
        return nullptr;
    }
    size_t index = hash_value & (capacity - 1);
    Entry* tombstone = nullptr;
    for (size_t probes = 0; probes < capacity; ++probes) {
        Entry* const entry = &entries[index];
        if (!Policy::occupied(*entry)) {
            if (Policy::deleted(*entry)) {
                if (!tombstone) tombstone = entry;
            } else {
                return tombstone ? tombstone : entry;
            }
        } else if (Policy::hash(*entry) == hash_value &&
                   vj_value_equal(Policy::key(*entry), key)) {
            return entry;
        }
        index = (index + 1) & (capacity - 1);
    }
    return tombstone;
}

template <typename Entry, typename Policy>
static const Entry* find_entry(const Entry* entries, size_t capacity,
                              VjValue key, uint32_t hash_value) {
    if (!entries || capacity == 0 || (capacity & (capacity - 1)) != 0) {
        return nullptr;
    }
    size_t index = hash_value & (capacity - 1);
    const Entry* tombstone = nullptr;
    for (size_t probes = 0; probes < capacity; ++probes) {
        const Entry* const entry = &entries[index];
        if (!Policy::occupied(*entry)) {
            if (Policy::deleted(*entry)) {
                if (!tombstone) tombstone = entry;
            } else {
                return tombstone ? tombstone : entry;
            }
        } else if (Policy::hash(*entry) == hash_value &&
                   vj_value_equal(Policy::key(*entry), key)) {
            return entry;
        }
        index = (index + 1) & (capacity - 1);
    }
    return tombstone;
}

template <typename Entry, typename Policy>
static bool grow(HashStorageView<Entry> storage,
                 const HashAllocator& allocator) {
    if (!storage.entries || !storage.capacity || !storage.tombstones ||
        !storage.count || *storage.capacity == 0 || !allocator.calloc_fn ||
        !allocator.free_fn || *storage.capacity >
                                  std::numeric_limits<size_t>::max() / 2) {
        return false;
    }
    size_t const new_capacity = *storage.capacity * 2;
    if (new_capacity > std::numeric_limits<size_t>::max() / sizeof(Entry)) {
        return false;
    }
    Entry* const new_entries = static_cast<Entry*>(
        allocator.calloc_fn(allocator.context, new_capacity, sizeof(Entry)));
    if (!new_entries) return false;

    for (size_t i = 0; i < *storage.capacity; ++i) {
        Entry const& old_entry = (*storage.entries)[i];
        if (!Policy::occupied(old_entry)) continue;
        Entry* const destination = find_entry<Entry, Policy>(
            new_entries, new_capacity, Policy::key(old_entry),
            Policy::hash(old_entry));
        if (!destination) {
            allocator.free_fn(allocator.context, new_entries);
            return false;
        }
        *destination = old_entry;
    }

    allocator.free_fn(allocator.context, *storage.entries);
    *storage.entries = new_entries;
    *storage.capacity = new_capacity;
    *storage.tombstones = 0;
    return true;
}

template <typename Entry, typename Policy>
static HashMutationResult insert_or_assign(
    HashStorageView<Entry> storage, const HashAllocator& allocator,
    size_t initial_order_capacity, VjValue key, VjValue value,
    uint32_t hash_value) {
    if (!storage.entries || !storage.count || !storage.capacity ||
        !storage.tombstones || !storage.insertion_order ||
        !storage.insertion_count || !storage.insertion_capacity ||
        !*storage.entries || *storage.capacity == 0 ||
        (*storage.capacity & (*storage.capacity - 1)) != 0 ||
        !allocator.calloc_fn || !allocator.free_fn ||
        !allocator.realloc_fn) {
        return HashMutationResult::InvalidStorage;
    }

    if (*storage.count > std::numeric_limits<size_t>::max() -
                             *storage.tombstones - 1) {
        return HashMutationResult::CapacityOverflow;
    }
    size_t const used_after_insert =
        *storage.count + *storage.tombstones + 1;
    if (used_after_insert > (*storage.capacity / 4) * 3 +
                                ((*storage.capacity % 4) * 3) / 4) {
        size_t const maximum_capacity =
            std::numeric_limits<size_t>::max() / sizeof(Entry);
        if (*storage.capacity > std::numeric_limits<size_t>::max() / 2 ||
            *storage.capacity > maximum_capacity / 2) {
            return HashMutationResult::CapacityOverflow;
        }
        if (!grow<Entry, Policy>(storage, allocator)) {
            return HashMutationResult::AllocationFailure;
        }
    }

    Entry* const entry = find_entry<Entry, Policy>(
        *storage.entries, *storage.capacity, key, hash_value);
    if (!entry) return HashMutationResult::InvalidStorage;
    if (Policy::occupied(*entry)) {
        Policy::replace(*entry, value);
        return HashMutationResult::Existing;
    }

    if (*storage.insertion_count == *storage.insertion_capacity) {
        size_t const old_capacity = *storage.insertion_capacity;
        size_t const next_capacity = old_capacity == 0
            ? initial_order_capacity
            : (old_capacity > std::numeric_limits<size_t>::max() / 2
                   ? 0
                   : old_capacity * 2);
        if (next_capacity == 0 ||
            next_capacity > std::numeric_limits<size_t>::max() / sizeof(VjValue)) {
            return HashMutationResult::CapacityOverflow;
        }
        VjValue* const next_order = static_cast<VjValue*>(
            allocator.realloc_fn(allocator.context, *storage.insertion_order,
                                 sizeof(VjValue) * next_capacity));
        if (!next_order) return HashMutationResult::AllocationFailure;
        *storage.insertion_order = next_order;
        *storage.insertion_capacity = next_capacity;
    }

    if (Policy::deleted(*entry)) --*storage.tombstones;
    Policy::initialize(*entry, key, value, hash_value);
    ++*storage.count;
    (*storage.insertion_order)[(*storage.insertion_count)++] = key;
    return HashMutationResult::Inserted;
}

template <typename Entry, typename Policy>
static const Entry* lookup(const HashLookupView<Entry>& storage, VjValue key,
                           uint32_t hash_value) {
    if (!storage.entries || !storage.count || !storage.capacity ||
        *storage.count == 0 || *storage.capacity == 0 ||
        (*storage.capacity & (*storage.capacity - 1)) != 0) {
        return nullptr;
    }
    Entry const* const entry = find_entry<Entry, Policy>(
        storage.entries, *storage.capacity, key, hash_value);
    return entry && Policy::occupied(*entry) ? entry : nullptr;
}

template <typename Entry, typename Policy>
static bool remove(HashStorageView<Entry> storage, VjValue key,
                   uint32_t hash_value) {
    if (!storage.entries || !storage.count || !storage.capacity ||
        !storage.tombstones || *storage.count == 0 || !*storage.entries) {
        return false;
    }
    Entry* const entry = find_entry<Entry, Policy>(
        *storage.entries, *storage.capacity, key, hash_value);
    if (!entry || !Policy::occupied(*entry)) return false;

    entry->occupied = false;
    entry->deleted = true;
    --*storage.count;
    ++*storage.tombstones;
    for (size_t i = 0; i < *storage.insertion_count; ++i) {
        if (!vj_value_equal((*storage.insertion_order)[i], key)) continue;
        if (i + 1 < *storage.insertion_count) {
            std::memmove(&(*storage.insertion_order)[i],
                         &(*storage.insertion_order)[i + 1],
                         sizeof(VjValue) * (*storage.insertion_count - i - 1));
        }
        --*storage.insertion_count;
        break;
    }
    return true;
}

template <typename Entry>
static void clear(HashStorageView<Entry> storage) {
    if (!storage.entries || !storage.count || !storage.capacity ||
        !storage.tombstones || !storage.insertion_count || !*storage.entries) {
        return;
    }
    std::memset(*storage.entries, 0, sizeof(Entry) * *storage.capacity);
    *storage.count = 0;
    *storage.tombstones = 0;
    *storage.insertion_count = 0;
}

} // namespace vj::collections::detail
