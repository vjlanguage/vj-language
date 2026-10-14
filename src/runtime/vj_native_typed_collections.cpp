/** @file vj_native_typed_collections.cpp */
#include "vj/value.hpp"
#include "vj/runtime/vj_native_collections_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"

#include <vector>

namespace vj::runtime {

static VjValue typed_unpack_value_bits(int64_t bits) {
    VjValue value;
    value.bits = static_cast<uint64_t>(bits);
    return value;
}

static int64_t typed_pack_value_bits(VjValue value) {
    return static_cast<int64_t>(value.bits);
}

#define VJ_MAX_COLLECTIONS 64
#define VJ_TYPED_HANDLE_SLOT_MASK 0xFFu
#define VJ_TYPED_HANDLE_KIND_SHIFT 8
#define VJ_TYPED_HANDLE_GEN_SHIFT 16
#define VJ_TYPED_HANDLE_KIND_MAP 1u
#define VJ_TYPED_HANDLE_KIND_SET 2u

struct NativeTypedMapEntry {
    VjValue key;
    VjValue value;
    NativeDynamicValueOwnership key_ownership{};
    NativeDynamicValueOwnership value_ownership{};
};

struct NativeTypedMap {
    bool in_use = false;
    uint32_t generation = 0;
    std::vector<NativeTypedMapEntry> entries;
};

struct NativeTypedSet {
    bool in_use = false;
    uint32_t generation = 0;
    struct Entry {
        VjValue value;
        NativeDynamicValueOwnership ownership{};
    };
    std::vector<Entry> values;
};

static NativeTypedMap* native_typed_maps() {
    static NativeTypedMap maps[VJ_MAX_COLLECTIONS];
    return maps;
}

static NativeTypedSet* native_typed_sets() {
    static NativeTypedSet sets[VJ_MAX_COLLECTIONS];
    return sets;
}

#define VJ_TYPED_HANDLE_SLOT_MASK 0xFFu
#define VJ_TYPED_HANDLE_KIND_SHIFT 8
#define VJ_TYPED_HANDLE_GEN_SHIFT 16
#define VJ_TYPED_HANDLE_KIND_MAP 1u
#define VJ_TYPED_HANDLE_KIND_SET 2u

static int64_t native_typed_handle_pack(int64_t slot, uint32_t gen, uint32_t kind) {
    return (static_cast<int64_t>(gen) << VJ_TYPED_HANDLE_GEN_SHIFT) |
           (static_cast<int64_t>(kind & 0xFFU) << VJ_TYPED_HANDLE_KIND_SHIFT) |
           (slot & VJ_TYPED_HANDLE_SLOT_MASK);
}

static bool native_typed_handle_unpack(int64_t id, uint32_t expect_kind, int64_t* out_slot,
                                       uint32_t* out_gen) {
    if (!out_slot || !out_gen || id < 0) {
        return false;
    }
    int64_t const slot = id & VJ_TYPED_HANDLE_SLOT_MASK;
    uint32_t const kind = static_cast<uint32_t>((id >> VJ_TYPED_HANDLE_KIND_SHIFT) & 0xFFU);
    uint32_t const gen =
        static_cast<uint32_t>((id >> VJ_TYPED_HANDLE_GEN_SHIFT) & 0xFFFFFFFFU);
    if (slot < 0 || slot >= VJ_MAX_COLLECTIONS || gen == 0U || kind != expect_kind) {
        return false;
    }
    *out_slot = slot;
    *out_gen = gen;
    return true;
}

static uint32_t native_typed_handle_next_gen(uint32_t gen) {
    uint32_t const next = gen + 1U;
    return next == 0U ? 1U : next;
}

// Native lowering can pass aggregate values as raw legacy handles while
// scalar values arrive as boxed VjValue bits.  Use the bits-aware comparator
// so typed collections keep structural equality parity with the VM.
static bool native_typed_value_equals(VjValue left, VjValue right) {
    return native_value_equals_bits_impl(static_cast<int64_t>(left.bits),
                                    static_cast<int64_t>(right.bits));
}

static bool native_typed_key_supported(VjValue value) {
    // Native arrays/objects can cross an `any` boundary as tagged integer
    // handles for legacy ABI reasons. They are not valid hash keys in the
    // initial collection contract, even though the payload uses the int tag.
    if (vj_is_int(value) &&
        native_collection_aggregate_handle_exists_impl(vj_as_int(value))) {
        return false;
    }
    return vj_is_int(value) || vj_is_bool(value) || vj_is_string(value);
}

static bool native_typed_retain_value(VjValue value, NativeDynamicValueOwnership* ownership) {
    return native_retain_stored_json_dynamic_value_impl(value.bits, ownership, false, true);
}

static void native_typed_release_map_entry(NativeTypedMapEntry& entry) {
    native_release_json_dynamic_value_impl(&entry.key_ownership);
    native_release_json_dynamic_value_impl(&entry.value_ownership);
}

static void native_typed_release_set_entry(NativeTypedSet::Entry& entry) {
    native_release_json_dynamic_value_impl(&entry.ownership);
}

static NativeTypedMap* native_typed_map_at(int64_t id) {
    int64_t slot = 0;
    uint32_t gen = 0;
    if (!native_typed_handle_unpack(id, VJ_TYPED_HANDLE_KIND_MAP, &slot, &gen)) return nullptr;
    NativeTypedMap* map = &native_typed_maps()[slot];
    if (!map->in_use || map->generation != gen) return nullptr;
    return map;
}

static NativeTypedSet* native_typed_set_at(int64_t id) {
    int64_t slot = 0;
    uint32_t gen = 0;
    if (!native_typed_handle_unpack(id, VJ_TYPED_HANDLE_KIND_SET, &slot, &gen)) return nullptr;
    NativeTypedSet* set = &native_typed_sets()[slot];
    if (!set->in_use || set->generation != gen) return nullptr;
    return set;
}

int64_t native_typed_map_new_impl(void) {
    for (int64_t i = 0; i < VJ_MAX_COLLECTIONS; ++i) {
        if (!native_typed_maps()[i].in_use) {
            for (NativeTypedMapEntry& entry : native_typed_maps()[i].entries) {
                native_typed_release_map_entry(entry);
            }
            native_typed_maps()[i].entries.clear();
            native_typed_maps()[i].in_use = true;
            if (native_typed_maps()[i].generation == 0U) {
                native_typed_maps()[i].generation = 1U;
            }
            native_register_runtime_cleanup_impl();
            return native_typed_handle_pack(i, native_typed_maps()[i].generation, VJ_TYPED_HANDLE_KIND_MAP);
        }
    }
    return -1;
}

int64_t native_typed_map_set_impl(int64_t id, int64_t key_bits, int64_t value_bits) {
    NativeTypedMap* map = native_typed_map_at(id);
    VjValue const key = typed_unpack_value_bits(key_bits);
    VjValue const value = typed_unpack_value_bits(value_bits);
    if (!map || !native_typed_key_supported(key)) return 0;
    for (NativeTypedMapEntry& entry : map->entries) {
        if (native_typed_value_equals(entry.key, key)) {
            NativeDynamicValueOwnership replacement;
            if (!native_typed_retain_value(value, &replacement)) return 0;
            native_release_json_dynamic_value_impl(&entry.value_ownership);
            entry.value_ownership = replacement;
            entry.value = value;
            return 1;
        }
    }
    NativeTypedMapEntry entry;
    entry.key = key;
    entry.value = value;
    if (!native_typed_retain_value(key, &entry.key_ownership) ||
        !native_typed_retain_value(value, &entry.value_ownership)) {
        native_typed_release_map_entry(entry);
        return 0;
    }
    map->entries.push_back(entry);
    return 1;
}

int64_t native_typed_map_get_impl(int64_t id, int64_t key_bits) {
    NativeTypedMap const* map = native_typed_map_at(id);
    VjValue const key = typed_unpack_value_bits(key_bits);
    if (!map || !native_typed_key_supported(key)) return typed_pack_value_bits(vj_value_null());
    for (const NativeTypedMapEntry& entry : map->entries) {
        if (native_typed_value_equals(entry.key, key)) return typed_pack_value_bits(entry.value);
    }
    return typed_pack_value_bits(vj_value_null());
}

int64_t native_typed_map_has_impl(int64_t id, int64_t key_bits) {
    NativeTypedMap const* map = native_typed_map_at(id);
    VjValue const key = typed_unpack_value_bits(key_bits);
    if (!map || !native_typed_key_supported(key)) return 0;
    for (const NativeTypedMapEntry& entry : map->entries) {
        if (native_typed_value_equals(entry.key, key)) return 1;
    }
    return 0;
}

int64_t native_typed_map_remove_impl(int64_t id, int64_t key_bits) {
    NativeTypedMap* map = native_typed_map_at(id);
    VjValue const key = typed_unpack_value_bits(key_bits);
    if (!map || !native_typed_key_supported(key)) return 0;
    for (size_t i = 0; i < map->entries.size(); ++i) {
        if (native_typed_value_equals(map->entries[i].key, key)) {
            native_typed_release_map_entry(map->entries[i]);
            map->entries.erase(map->entries.begin() + static_cast<ptrdiff_t>(i));
            return 1;
        }
    }
    return 0;
}

int64_t native_typed_map_size_impl(int64_t id) {
    NativeTypedMap const* map = native_typed_map_at(id);
    return map ? static_cast<int64_t>(map->entries.size()) : 0;
}

static int64_t native_typed_map_array(int64_t id, bool values) {
    NativeTypedMap const* map = native_typed_map_at(id);
    void* array = native_collection_array_new_impl(map ? map->entries.size() : 0);
    if (!array) return typed_pack_value_bits(vj_value_null());
    if (map) {
        for (const NativeTypedMapEntry& entry : map->entries) {
            if (!native_collection_array_push_impl(array, typed_pack_value_bits(values ? entry.value : entry.key))) break;
        }
    }
    return native_collection_array_return_impl(array);
}

int64_t native_typed_map_keys_impl(int64_t id) { return native_typed_map_array(id, false); }
int64_t native_typed_map_values_impl(int64_t id) { return native_typed_map_array(id, true); }

int64_t native_typed_map_entries_impl(int64_t id) {
    NativeTypedMap const* map = native_typed_map_at(id);
    void* result = native_collection_array_new_impl(map ? map->entries.size() : 0);
    if (!result) return typed_pack_value_bits(vj_value_null());
    if (map) {
        for (const NativeTypedMapEntry& entry : map->entries) {
            void* pair = native_collection_array_new_impl(2);
            if (!pair || !native_collection_array_push_impl(pair, typed_pack_value_bits(entry.key)) ||
                !native_collection_array_push_impl(pair, typed_pack_value_bits(entry.value)) ||
                !native_collection_array_push_impl(result, typed_pack_value_bits(vj_value_obj(static_cast<VjObj*>(pair))))) {
                break;
            }
        }
    }
    return native_collection_array_return_impl(result);
}

int64_t native_typed_map_clear_impl(int64_t id) {
    NativeTypedMap* map = native_typed_map_at(id);
    if (!map) return 0;
    for (NativeTypedMapEntry& entry : map->entries) native_typed_release_map_entry(entry);
    map->entries.clear();
    return 1;
}

int64_t native_typed_map_free_impl(int64_t id) {
    int64_t slot = 0;
    uint32_t gen = 0;
    if (!native_typed_handle_unpack(id, VJ_TYPED_HANDLE_KIND_MAP, &slot, &gen)) {
        return 0;
    }
    NativeTypedMap* map = &native_typed_maps()[slot];
    if (!map->in_use || map->generation != gen) return 0;
    for (NativeTypedMapEntry& entry : map->entries) native_typed_release_map_entry(entry);
    map->entries.clear();
    map->in_use = false;
    map->generation = native_typed_handle_next_gen(gen);
    return 1;
}

int64_t native_typed_map_equal_impl(int64_t left_id, int64_t right_id) {
    NativeTypedMap const* left = native_typed_map_at(left_id);
    NativeTypedMap const* right = native_typed_map_at(right_id);
    if (!left || !right || left->entries.size() != right->entries.size()) return 0;
    for (const NativeTypedMapEntry& entry : left->entries) {
        bool found = false;
        for (const NativeTypedMapEntry& other : right->entries) {
            if (native_typed_value_equals(entry.key, other.key)) {
                found = true;
                if (!native_typed_value_equals(entry.value, other.value)) return 0;
                break;
            }
        }
        if (!found) return 0;
    }
    return 1;
}

int64_t native_typed_set_new_impl(void) {
    for (int64_t i = 0; i < VJ_MAX_COLLECTIONS; ++i) {
        if (!native_typed_sets()[i].in_use) {
            for (NativeTypedSet::Entry& entry : native_typed_sets()[i].values) {
                native_typed_release_set_entry(entry);
            }
            native_typed_sets()[i].values.clear();
            native_typed_sets()[i].in_use = true;
            if (native_typed_sets()[i].generation == 0U) {
                native_typed_sets()[i].generation = 1U;
            }
            native_register_runtime_cleanup_impl();
            return native_typed_handle_pack(i, native_typed_sets()[i].generation, VJ_TYPED_HANDLE_KIND_SET);
        }
    }
    return -1;
}

int64_t native_typed_set_add_impl(int64_t id, int64_t value_bits) {
    NativeTypedSet* set = native_typed_set_at(id);
    VjValue const value = typed_unpack_value_bits(value_bits);
    if (!set || !native_typed_key_supported(value)) return 0;
    for (const NativeTypedSet::Entry& existing : set->values) {
        if (native_typed_value_equals(existing.value, value)) {
            return 0;
        }
    }
    NativeTypedSet::Entry entry;
    entry.value = value;
    if (!native_typed_retain_value(value, &entry.ownership)) return 0;
    set->values.push_back(entry);
    return 1;
}

int64_t native_typed_set_has_impl(int64_t id, int64_t value_bits) {
    NativeTypedSet const* set = native_typed_set_at(id);
    VjValue const value = typed_unpack_value_bits(value_bits);
    if (!set || !native_typed_key_supported(value)) return 0;
    for (const NativeTypedSet::Entry& existing : set->values) {
        if (native_typed_value_equals(existing.value, value)) {
            return 1;
        }
    }
    return 0;
}

int64_t native_typed_set_remove_impl(int64_t id, int64_t value_bits) {
    NativeTypedSet* set = native_typed_set_at(id);
    VjValue const value = typed_unpack_value_bits(value_bits);
    if (!set || !native_typed_key_supported(value)) return 0;
    for (size_t i = 0; i < set->values.size(); ++i) {
        if (native_typed_value_equals(set->values[i].value, value)) {
            native_typed_release_set_entry(set->values[i]);
            set->values.erase(set->values.begin() + static_cast<ptrdiff_t>(i));
            return 1;
        }
    }
    return 0;
}

int64_t native_typed_set_size_impl(int64_t id) {
    NativeTypedSet const* set = native_typed_set_at(id);
    return set ? static_cast<int64_t>(set->values.size()) : 0;
}

int64_t native_typed_set_values_impl(int64_t id) {
    NativeTypedSet const* set = native_typed_set_at(id);
    void* array = native_collection_array_new_impl(set ? set->values.size() : 0);
    if (!array) return typed_pack_value_bits(vj_value_null());
    if (set) {
        for (const NativeTypedSet::Entry& entry : set->values) {
            if (!native_collection_array_push_impl(array, typed_pack_value_bits(entry.value))) {
                break;
            }
        }
    }
    return native_collection_array_return_impl(array);
}

int64_t native_typed_set_clear_impl(int64_t id) {
    NativeTypedSet* set = native_typed_set_at(id);
    if (!set) return 0;
    for (NativeTypedSet::Entry& entry : set->values) native_typed_release_set_entry(entry);
    set->values.clear();
    return 1;
}

int64_t native_typed_set_free_impl(int64_t id) {
    int64_t slot = 0;
    uint32_t gen = 0;
    if (!native_typed_handle_unpack(id, VJ_TYPED_HANDLE_KIND_SET, &slot, &gen)) {
        return 0;
    }
    NativeTypedSet* set = &native_typed_sets()[slot];
    if (!set->in_use || set->generation != gen) return 0;
    for (NativeTypedSet::Entry& entry : set->values) native_typed_release_set_entry(entry);
    set->values.clear();
    set->in_use = false;
    set->generation = native_typed_handle_next_gen(gen);
    return 1;
}

int64_t native_typed_set_equal_impl(int64_t left_id, int64_t right_id) {
    NativeTypedSet const* left = native_typed_set_at(left_id);
    NativeTypedSet const* right = native_typed_set_at(right_id);
    if (!left || !right || left->values.size() != right->values.size()) return 0;
    for (const NativeTypedSet::Entry& entry : left->values) {
        bool found = false;
        for (const NativeTypedSet::Entry& other : right->values) {
            if (native_typed_value_equals(entry.value, other.value)) {
                found = true;
                break;
            }
        }
        if (!found) return 0;
    }
    return 1;
}


bool native_typed_map_exists_impl(int64_t value_bits) {
    return native_typed_map_at(value_bits) != nullptr;
}

}  // namespace vj::runtime
