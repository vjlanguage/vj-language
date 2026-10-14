/** @file vj_native_collections.cpp */
#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_collections_impl.hpp"
#include "vj/runtime/vj_native_string_core_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstring>

namespace vj::runtime {

#define VJ_MAX_COLLECTIONS 64
#define VJ_MAP_BUCKETS 64

struct VjMapEntry {
    VjNativeString* key;
    VjNativeString* value;
    VjMapEntry* next;
};

struct VjMap {
    VjMapEntry* buckets[VJ_MAP_BUCKETS];
    int64_t size;
    int in_use;
};

static VjMap vj_rt_maps[VJ_MAX_COLLECTIONS];

static uint32_t djb2_hash(const VjNativeString* str) {
    if (!str) {
        return 5381U;
    }
    uint32_t hash = 5381;
    for (int64_t i = 0; i < str->length; ++i) {
        hash = ((hash << 5) + hash) + (uint32_t)(unsigned char)str->chars[i];
    }
    return hash;
}

int64_t native_map_new_impl(void) {
    for (int i = 0; i < VJ_MAX_COLLECTIONS; i++) {
        if (!vj_rt_maps[i].in_use) {
            memset(&vj_rt_maps[i], 0, sizeof(VjMap));
            vj_rt_maps[i].in_use = 1;
            return (int64_t)i;
        }
    }
    return -1;
}

int64_t native_map_set_impl(int64_t id, const VjNativeString* key, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return 0;
    if (!key || !value) return 0;
    VjMap* m = &vj_rt_maps[id];
    uint32_t const bucket = djb2_hash(key) % VJ_MAP_BUCKETS;

    // Update existing
    for (VjMapEntry* e = m->buckets[bucket]; e; e = e->next) {
        if (string_equals_impl(e->key, key)) {
            vj_heap_free(e->value);
            e->value = native_clone_string_impl(value);
            return 1;
        }
    }

    // Insert new
    VjMapEntry* entry = (VjMapEntry*)vj_heap_alloc(sizeof(VjMapEntry));
    entry->key = native_clone_string_impl(key);
    entry->value = native_clone_string_impl(value);
    entry->next = m->buckets[bucket];
    m->buckets[bucket] = entry;
    m->size++;
    return 1;
}

VjNativeString* native_map_get_impl(int64_t id, const VjNativeString* key) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return native_make_string_impl("", 0);
    if (!key) return native_make_string_impl("", 0);
    VjMap const* m = &vj_rt_maps[id];
    uint32_t const bucket = djb2_hash(key) % VJ_MAP_BUCKETS;
    for (VjMapEntry const* e = m->buckets[bucket]; e; e = e->next) {
        if (string_equals_impl(e->key, key)) return native_clone_string_impl(e->value);
    }
    return native_make_string_impl("", 0);
}

int64_t native_map_has_impl(int64_t id, const VjNativeString* key) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return 0;
    if (!key) return 0;
    VjMap const* m = &vj_rt_maps[id];
    uint32_t const bucket = djb2_hash(key) % VJ_MAP_BUCKETS;
    for (VjMapEntry const* e = m->buckets[bucket]; e; e = e->next) {
        if (string_equals_impl(e->key, key)) return 1;
    }
    return 0;
}

int64_t native_map_remove_impl(int64_t id, const VjNativeString* key) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return 0;
    if (!key) return 0;
    VjMap* m = &vj_rt_maps[id];
    uint32_t const bucket = djb2_hash(key) % VJ_MAP_BUCKETS;
    VjMapEntry* prev = nullptr;
    for (VjMapEntry* e = m->buckets[bucket]; e; prev = e, e = e->next) {
        if (string_equals_impl(e->key, key)) {
            if (prev) {
                prev->next = e->next;
            } else {
                m->buckets[bucket] = e->next;
            }
            vj_heap_free(e->key); vj_heap_free(e->value); vj_heap_free(e);
            m->size--;
            return 1;
        }
    }
    return 0;
}

int64_t native_map_size_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return 0;
    return vj_rt_maps[id].size;
}

VjNativeString* native_map_keys_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return native_make_string_cstr_impl("[]");
    VjMap const* m = &vj_rt_maps[id];
    // Build JSON array string
    size_t cap = 256;
    size_t len = 0;
    char* buf = (char*)vj_heap_alloc(cap);
    buf[len++] = '[';
    int first = 1;
    for (int b = 0; b < VJ_MAP_BUCKETS; b++) {
        for (VjMapEntry const* e = m->buckets[b]; e; e = e->next) {
            size_t const klen = (size_t)e->key->length;
            size_t const need = len + klen + 6;
            if (need > cap) { cap = need * 2; buf = (char*)vj_heap_realloc(buf, cap); }
            if (!first) buf[len++] = ',';
            buf[len++] = '"';
            memcpy(buf + len, e->key->chars, klen); len += klen;
            buf[len++] = '"';
            first = 0;
        }
    }
    buf[len++] = ']';
    buf[len] = '\0';
    VjNativeString* result = native_make_string_impl(buf, len);
    vj_heap_free(buf);
    return result;
}

VjNativeString* native_map_values_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return native_make_string_cstr_impl("[]");
    VjMap const* m = &vj_rt_maps[id];
    size_t cap = 256;
    size_t len = 0;
    char* buf = (char*)vj_heap_alloc(cap);
    buf[len++] = '[';
    int first = 1;
    for (int b = 0; b < VJ_MAP_BUCKETS; b++) {
        for (VjMapEntry const* e = m->buckets[b]; e; e = e->next) {
            size_t const vlen = (size_t)e->value->length;
            size_t const need = len + vlen + 6;
            if (need > cap) { cap = need * 2; buf = (char*)vj_heap_realloc(buf, cap); }
            if (!first) buf[len++] = ',';
            buf[len++] = '"';
            memcpy(buf + len, e->value->chars, vlen); len += vlen;
            buf[len++] = '"';
            first = 0;
        }
    }
    buf[len++] = ']';
    buf[len] = '\0';
    VjNativeString* result = native_make_string_impl(buf, len);
    vj_heap_free(buf);
    return result;
}

int64_t native_map_clear_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_maps[id].in_use) return 0;
    VjMap* m = &vj_rt_maps[id];
    for (int b = 0; b < VJ_MAP_BUCKETS; b++) {
        VjMapEntry* e = m->buckets[b];
        while (e) {
            VjMapEntry* next = e->next;
            vj_heap_free(e->key); vj_heap_free(e->value); vj_heap_free(e);
            e = next;
        }
        m->buckets[b] = nullptr;
    }
    m->size = 0;
    return 1;
}

int64_t native_map_free_impl(int64_t id) {
    native_map_clear_impl(id);
    if (id >= 0 && id < VJ_MAX_COLLECTIONS) vj_rt_maps[id].in_use = 0;
    return 1;
}

// ============================================================================
// HashSet Functions
// ============================================================================

struct VjSetEntry {
    VjNativeString* value;
    VjSetEntry* next;
};

struct VjSet {
    VjSetEntry* buckets[VJ_MAP_BUCKETS];
    int64_t size;
    int in_use;
};

static VjSet vj_rt_sets[VJ_MAX_COLLECTIONS];

int64_t native_set_new_impl(void) {
    for (int i = 0; i < VJ_MAX_COLLECTIONS; i++) {
        if (!vj_rt_sets[i].in_use) {
            memset(&vj_rt_sets[i], 0, sizeof(VjSet));
            vj_rt_sets[i].in_use = 1;
            return (int64_t)i;
        }
    }
    return -1;
}

int64_t native_set_add_impl(int64_t id, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return 0;
    if (!value) return 0;
    VjSet* s = &vj_rt_sets[id];
    uint32_t const bucket = djb2_hash(value) % VJ_MAP_BUCKETS;
    for (VjSetEntry const* e = s->buckets[bucket]; e; e = e->next) {
        if (string_equals_impl(e->value, value)) return 0; // already exists
    }
    VjSetEntry* entry = (VjSetEntry*)vj_heap_alloc(sizeof(VjSetEntry));
    entry->value = native_clone_string_impl(value);
    entry->next = s->buckets[bucket];
    s->buckets[bucket] = entry;
    s->size++;
    return 1;
}

int64_t native_set_has_impl(int64_t id, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return 0;
    if (!value) return 0;
    VjSet const* s = &vj_rt_sets[id];
    uint32_t const bucket = djb2_hash(value) % VJ_MAP_BUCKETS;
    for (VjSetEntry const* e = s->buckets[bucket]; e; e = e->next) {
        if (string_equals_impl(e->value, value)) return 1;
    }
    return 0;
}

int64_t native_set_remove_impl(int64_t id, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return 0;
    if (!value) return 0;
    VjSet* s = &vj_rt_sets[id];
    uint32_t const bucket = djb2_hash(value) % VJ_MAP_BUCKETS;
    VjSetEntry* prev = nullptr;
    for (VjSetEntry* e = s->buckets[bucket]; e; prev = e, e = e->next) {
        if (string_equals_impl(e->value, value)) {
            if (prev) {
                prev->next = e->next;
            } else {
                s->buckets[bucket] = e->next;
            }
            vj_heap_free(e->value); vj_heap_free(e);
            s->size--;
            return 1;
        }
    }
    return 0;
}

int64_t native_set_size_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return 0;
    return vj_rt_sets[id].size;
}

VjNativeString* native_set_values_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return native_make_string_cstr_impl("[]");
    VjSet const* s = &vj_rt_sets[id];
    size_t cap = 256;
    size_t len = 0;
    char* buf = (char*)vj_heap_alloc(cap);
    buf[len++] = '[';
    int first = 1;
    for (int b = 0; b < VJ_MAP_BUCKETS; b++) {
        for (VjSetEntry const* e = s->buckets[b]; e; e = e->next) {
            size_t const vlen = (size_t)e->value->length;
            size_t const need = len + vlen + 6;
            if (need > cap) { cap = need * 2; buf = (char*)vj_heap_realloc(buf, cap); }
            if (!first) buf[len++] = ',';
            buf[len++] = '"';
            memcpy(buf + len, e->value->chars, vlen); len += vlen;
            buf[len++] = '"';
            first = 0;
        }
    }
    buf[len++] = ']';
    buf[len] = '\0';
    VjNativeString* result = native_make_string_impl(buf, len);
    vj_heap_free(buf);
    return result;
}

int64_t native_set_clear_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_sets[id].in_use) return 0;
    VjSet* s = &vj_rt_sets[id];
    for (int b = 0; b < VJ_MAP_BUCKETS; b++) {
        VjSetEntry* e = s->buckets[b];
        while (e) {
            VjSetEntry* next = e->next;
            vj_heap_free(e->value); vj_heap_free(e);
            e = next;
        }
        s->buckets[b] = nullptr;
    }
    s->size = 0;
    return 1;
}

int64_t native_set_free_impl(int64_t id) {
    native_set_clear_impl(id);
    if (id >= 0 && id < VJ_MAX_COLLECTIONS) vj_rt_sets[id].in_use = 0;
    return 1;
}

// ============================================================================
// Vector Functions
// ============================================================================

struct VjVec {
    VjNativeString** items;
    int64_t size;
    int64_t capacity;
    int in_use;
};

static VjVec vj_rt_vecs[VJ_MAX_COLLECTIONS];

int64_t native_vec_new_impl(void) {
    for (int i = 0; i < VJ_MAX_COLLECTIONS; i++) {
        if (!vj_rt_vecs[i].in_use) {
            vj_rt_vecs[i].items = (VjNativeString**)vj_heap_calloc(16, sizeof(VjNativeString*));
            vj_rt_vecs[i].size = 0;
            vj_rt_vecs[i].capacity = 16;
            vj_rt_vecs[i].in_use = 1;
            return (int64_t)i;
        }
    }
    return -1;
}

int64_t native_vec_push_impl(int64_t id, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    VjVec* v = &vj_rt_vecs[id];
    if (v->size >= v->capacity) {
        v->capacity *= 2;
        v->items = (VjNativeString**)vj_heap_realloc(v->items, (size_t)v->capacity * sizeof(VjNativeString*));
    }
    v->items[v->size++] = native_clone_string_impl(value);
    return 1;
}

VjNativeString* native_vec_pop_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return native_make_string_impl("", 0);
    VjVec* v = &vj_rt_vecs[id];
    if (v->size <= 0) return native_make_string_impl("", 0);
    VjNativeString* val = v->items[--v->size];
    VjNativeString* result = native_clone_string_impl(val);
    vj_heap_free(val);
    return result;
}

VjNativeString* native_vec_get_impl(int64_t id, int64_t index) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return native_make_string_impl("", 0);
    VjVec const* v = &vj_rt_vecs[id];
    if (index < 0 || index >= v->size) return native_make_string_impl("", 0);
    return native_clone_string_impl(v->items[index]);
}

int64_t native_vec_set_impl(int64_t id, int64_t index, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    VjVec const* v = &vj_rt_vecs[id];
    if (index < 0 || index >= v->size) return 0;
    vj_heap_free(v->items[index]);
    v->items[index] = native_clone_string_impl(value);
    return 1;
}

int64_t native_vec_size_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    return vj_rt_vecs[id].size;
}

int64_t native_vec_remove_impl(int64_t id, int64_t index) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    VjVec* v = &vj_rt_vecs[id];
    if (index < 0 || index >= v->size) return 0;
    vj_heap_free(v->items[index]);
    for (int64_t i = index; i < v->size - 1; i++) v->items[i] = v->items[i + 1];
    v->size--;
    return 1;
}

int64_t native_vec_clear_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    VjVec* v = &vj_rt_vecs[id];
    for (int64_t i = 0; i < v->size; i++) vj_heap_free(v->items[i]);
    v->size = 0;
    return 1;
}

int64_t native_vec_contains_impl(int64_t id, const VjNativeString* value) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    if (!value) return 0;
    VjVec const* v = &vj_rt_vecs[id];
    for (int64_t i = 0; i < v->size; i++) {
        if (v->items[i] && string_equals_impl(v->items[i], value)) return 1;
    }
    return 0;
}

int64_t native_vec_capacity_impl(int64_t id) {
    if (id < 0 || id >= VJ_MAX_COLLECTIONS || !vj_rt_vecs[id].in_use) return 0;
    return vj_rt_vecs[id].capacity;
}

int64_t native_vec_free_impl(int64_t id) {
    vj_vec_clear(id);
    if (id >= 0 && id < VJ_MAX_COLLECTIONS) {
        vj_heap_free(vj_rt_vecs[id].items);
        vj_rt_vecs[id].items = nullptr;
        vj_rt_vecs[id].in_use = 0;
    }
    return 1;
}


}  // namespace vj::runtime
