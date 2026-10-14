/**
 * @file obj_size.cpp
 * @brief Object Size Optimization Implementation
 */

#include "vj/runtime/obj_size_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>

namespace vj::runtime {

VjSizeCategory size_categorize_impl(size_t size) {
    if (size <= 16) return VJ_SIZE_TINY;
    if (size <= 64) return VJ_SIZE_SMALL;
    if (size <= 256) return VJ_SIZE_MEDIUM;
    if (size <= 4096) return VJ_SIZE_LARGE;
    return VJ_SIZE_HUGE;
}

namespace {

const char* size_category_name(VjSizeCategory cat) {
    switch (cat) {
        case VJ_SIZE_TINY:   return "tiny";
        case VJ_SIZE_SMALL:  return "small";
        case VJ_SIZE_MEDIUM: return "medium";
        case VJ_SIZE_LARGE:  return "large";
        case VJ_SIZE_HUGE:   return "huge";
        default:             return "unknown";
    }
}

}  // namespace

VjSizeInfo size_analyze_impl(const char* type_name, size_t struct_size,
                             size_t useful_bytes) {
    VjSizeInfo info;

    info.type_name = type_name;
    info.struct_size = struct_size;
    info.aligned_size = vj_align_up(struct_size, VJ_MIN_ALIGN);
    info.min_alloc = vj_align_up(struct_size, VJ_MIN_ALIGN);
    info.category = size_categorize_impl(struct_size);
    info.useful_bytes = static_cast<uint32_t>(useful_bytes);
    info.padding_bytes = static_cast<uint32_t>(info.aligned_size - useful_bytes);

    if (info.aligned_size > 0) {
        info.efficiency = static_cast<float>(useful_bytes) / static_cast<float>(info.aligned_size);
    } else {
        info.efficiency = 0.0F;
    }

    return info;
}

void size_print_analysis_impl(const VjSizeAnalysis* analysis) {
    if (!analysis) return;

    printf("=== Object Size Analysis ===\n");
    printf("Total types analyzed: %zu\n", analysis->total_types);
    printf("Total size: %zu bytes\n", analysis->total_size);
    printf("Total padding: %zu bytes\n", analysis->total_padding);
    printf("Average efficiency: %.1f%%\n\n", analysis->average_efficiency * 100.0F);

    printf("%-20s %8s %8s %8s %8s %8s %8s\n",
           "Type", "Struct", "Aligned", "Useful", "Padding", "Effic.", "Category");
    printf("%-20s %8s %8s %8s %8s %8s %8s\n",
           "----", "------", "-------", "------", "-------", "------", "--------");

    for (size_t i = 0; i < analysis->total_types; i++) {
        const VjSizeInfo* info = &analysis->types[i];
        printf("%-20s %8zu %8zu %8u %8u %6.1f%% %8s\n", info->type_name, info->struct_size,
               info->aligned_size, info->useful_bytes, info->padding_bytes,
               info->efficiency * 100.0F, size_category_name(info->category));
    }

    printf("================================\n");
}

void* cache_aligned_alloc_impl(size_t size) {
#ifdef _WIN32
    return _aligned_malloc(size, VJ_CACHE_LINE_SIZE);
#elif defined(__APPLE__) || defined(__linux__)
    void* ptr = nullptr;
    if (posix_memalign(&ptr, VJ_CACHE_LINE_SIZE, size) != 0) {
        return nullptr;
    }
    return ptr;
#else
    size_t const total = size + VJ_CACHE_LINE_SIZE + sizeof(void*);
    void* raw = static_cast<void*>(vj_heap_alloc(total));
    if (!raw) return nullptr;

    void* aligned = vj_align_ptr(static_cast<char*>(raw) + sizeof(void*), VJ_CACHE_LINE_SIZE);
    (static_cast<void**>(aligned))[-1] = raw;
    return aligned;
#endif
}

void cache_aligned_free_impl(void* ptr) {
    if (!ptr) return;

#ifdef _WIN32
    _aligned_free(ptr);
#elif defined(__APPLE__) || defined(__linux__)
    vj_heap_free(ptr);
#else
    void* raw = (static_cast<void**>(ptr))[-1];
    vj_heap_free(raw);
#endif
}

void opt_string_init_impl(VjOptString* s, const char* data, size_t length) {
    if (!s) return;

    if (length <= VJ_SSO_CAPACITY) {
        s->is_small = 1;
        s->is_interned = 0;
        memcpy(s->storage.small.data, data, length);
        s->storage.small.data[length] = '\0';
        s->storage.small.length = static_cast<uint8_t>(length);
    } else {
        s->is_small = 0;
        s->is_interned = 0;
        s->storage.heap.length = static_cast<uint32_t>(length);
        s->storage.heap.capacity = static_cast<uint32_t>(vj_obj_size_detail::next_power_of_2(length + 1));
        s->storage.heap.data = static_cast<char*>(vj_heap_alloc(s->storage.heap.capacity));
        if (s->storage.heap.data) {
            memcpy(s->storage.heap.data, data, length);
            s->storage.heap.data[length] = '\0';
        }
    }
}

void opt_string_destroy_impl(VjOptString* s) {
    if (!s) return;

    if (!s->is_small && s->storage.heap.data) {
        vj_heap_free(s->storage.heap.data);
        s->storage.heap.data = nullptr;
    }
}

bool opt_string_equals_impl(const VjOptString* a, const VjOptString* b) {
    if (!a || !b) return a == b;

    uint32_t const len_a = vj_str_length(a);
    uint32_t const len_b = vj_str_length(b);

    if (len_a != len_b) return false;

    return memcmp(vj_str_data(a), vj_str_data(b), len_a) == 0;
}

void opt_array_init_impl(VjOptArray* a) {
    if (!a) return;

    a->is_small = 1;
    a->count = 0;
    memset(reinterpret_cast<void*>(a->storage.small.data), 0, sizeof(a->storage.small.data));
}

bool opt_array_push_impl(VjOptArray* a, void* element) {
    if (!a) return false;

    if (a->is_small) {
        if (a->count < VJ_SMALL_ARRAY_CAPACITY) {
            a->storage.small.data[a->count++] = element;
            return true;
        }

        void** heap_data = static_cast<void**>(vj_heap_alloc(sizeof(void*) * 8));
        if (!heap_data) return false;

        for (int i = 0; i < a->count; i++) {
            heap_data[i] = a->storage.small.data[i];
        }
        heap_data[a->count] = element;

        a->is_small = 0;
        a->storage.heap.data = heap_data;
        a->storage.heap.length = a->count + 1;
        a->storage.heap.capacity = 8;
        a->count = 0;
        return true;
    }

    if (a->storage.heap.length >= a->storage.heap.capacity) {
        uint32_t const new_cap = a->storage.heap.capacity * 2;
        void** new_data = static_cast<void**>(vj_heap_realloc(
            reinterpret_cast<void*>(a->storage.heap.data), sizeof(void*) * new_cap));
        if (!new_data) return false;
        a->storage.heap.data = new_data;
        a->storage.heap.capacity = new_cap;
    }

    a->storage.heap.data[a->storage.heap.length++] = element;
    return true;
}

void* opt_array_get_impl(const VjOptArray* a, uint32_t index) {
    if (!a) return nullptr;

    uint32_t const length = vj_arr_length(a);
    if (index >= length) return nullptr;

    if (a->is_small) {
        return a->storage.small.data[index];
    }
    return a->storage.heap.data[index];
}

void opt_array_destroy_impl(VjOptArray* a) {
    if (!a) return;

    if (!a->is_small && a->storage.heap.data) {
        vj_heap_free(reinterpret_cast<void*>(a->storage.heap.data));
        a->storage.heap.data = nullptr;
    }
}

}  // namespace vj::runtime
