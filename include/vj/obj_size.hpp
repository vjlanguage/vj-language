/**
 * @file obj_size.h
 * @brief Object Size Optimization Utilities
 * 
 * This module provides utilities for optimizing object sizes in memory:
 * - Size analysis for runtime objects
 * - Packed structure definitions
 * - Small object representations
 * - Tagged pointer utilities
 */

#ifndef VJ_OBJ_SIZE_HPP
#define VJ_OBJ_SIZE_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Compiler-Specific Attributes
// ============================================================================

#ifdef _MSC_VER
    #define VJ_PACKED_BEGIN __pragma(pack(push, 1))
    #define VJ_PACKED_END   __pragma(pack(pop))
    #define VJ_PACKED
    #define VJ_ALIGNED(n)   __declspec(align(n))
    #define VJ_LIKELY(x)    (x)
    #define VJ_UNLIKELY(x)  (x)
#else
    #define VJ_PACKED_BEGIN
    #define VJ_PACKED_END
    #define VJ_PACKED       __attribute__((packed))
    #define VJ_ALIGNED(n)   __attribute__((aligned(n)))
    #define VJ_LIKELY(x)    __builtin_expect(!!(x), 1)
    #define VJ_UNLIKELY(x)  __builtin_expect(!!(x), 0)
#endif

// ============================================================================
// Size Constants
// ============================================================================

/** Cache line size (typical modern CPU) */
#define VJ_CACHE_LINE_SIZE  64

/** Word size */
#define VJ_WORD_SIZE        sizeof(void*)

/** Minimum allocation alignment */
#define VJ_MIN_ALIGN        8

/** Maximum small integer for tagged pointers */
#define VJ_SMALL_INT_MAX    ((1LL << 47) - 1)
#define VJ_SMALL_INT_MIN    (-(1LL << 47))

// ============================================================================
// Tagged Pointer Utilities
// ============================================================================

/**
 * Tag bits used in pointer tagging.
 * Since aligned pointers have low bits clear, we can use them for type info.
 */
enum VjPtrTag {
    VJ_PTR_TAG_OBJECT   = 0,  // Regular object pointer
    VJ_PTR_TAG_INT      = 1,  // Small integer (shifted)
    VJ_PTR_TAG_SYMBOL   = 2,  // Symbol ID
    VJ_PTR_TAG_SPECIAL  = 3,  // Special values (null, true, false, undefined)
};

#define VJ_PTR_TAG_BITS     2
#define VJ_PTR_TAG_MASK     ((1ULL << VJ_PTR_TAG_BITS) - 1)
#define VJ_PTR_ALIGN        (1ULL << VJ_PTR_TAG_BITS)

/** Create a tagged pointer */
static inline uintptr_t vj_tag_ptr(void* ptr, VjPtrTag tag) {
    return ((uintptr_t)ptr) | ((uintptr_t)tag);
}

/** Extract pointer from tagged pointer */
static inline void* vj_untag_ptr(uintptr_t tagged) {
    return (void*)(tagged & ~VJ_PTR_TAG_MASK);
}

/** Get tag from tagged pointer */
static inline VjPtrTag vj_get_ptr_tag(uintptr_t tagged) {
    return (VjPtrTag)(tagged & VJ_PTR_TAG_MASK);
}

/** Check if tagged value is a small integer */
static inline bool vj_is_tagged_int(uintptr_t tagged) {
    return (tagged & VJ_PTR_TAG_MASK) == VJ_PTR_TAG_INT;
}

/** Create tagged small integer */
static inline uintptr_t vj_tag_int(int32_t value) {
    return ((uintptr_t)(uint32_t)value << VJ_PTR_TAG_BITS) | VJ_PTR_TAG_INT;
}

/** Extract integer from tagged value */
static inline int32_t vj_untag_int(uintptr_t tagged) {
    return (int32_t)(tagged >> VJ_PTR_TAG_BITS);
}

// ============================================================================
// Compact Object Header
// ============================================================================

/**
 * Compact object header using bitfields.
 * Reduces header size from 24 bytes to 8 bytes on 64-bit systems.
 */
struct VjCompactHeader {
    uint32_t type     : 4;   // Object type (up to 16 types)
    uint32_t marked   : 1;   // GC mark bit
    uint32_t color    : 2;   // Tri-color marking (white/gray/black)
    uint32_t pinned   : 1;   // Cannot be moved
    uint32_t flags    : 8;   // Type-specific flags
    uint32_t size_cls : 4;   // Size class (for allocator)
    uint32_t _pad     : 12;  // Reserved
    uint32_t hash;           // Identity hash code
};

static_assert(sizeof(VjCompactHeader) == 8, "VjCompactHeader should be 8 bytes");

// ============================================================================
// Small String Optimization
// ============================================================================

#define VJ_SSO_CAPACITY  ((sizeof(void*) * 2) - 1)  // 15 bytes on 64-bit

struct VjOptStringHeap {
    char* data;
    uint32_t length;
    uint32_t capacity;
};

struct VjOptStringSmall {
    char data[VJ_SSO_CAPACITY];
    uint8_t length;
};

/**
 * String with small string optimization.
 * Short strings are stored inline, longer ones on heap.
 */
struct VjOptString {
    union {
        VjOptStringHeap heap;
        VjOptStringSmall small;
    } storage;
    uint8_t is_small : 1;        // Small string flag
    uint8_t is_interned : 1;     // Interned string flag
    uint8_t _pad : 6;
};

/** Check if string uses small optimization */
static inline bool vj_str_is_small(const VjOptString* s) {
    return s->is_small;
}

/** Get string data pointer */
static inline const char* vj_str_data(const VjOptString* s) {
    return s->is_small ? s->storage.small.data : s->storage.heap.data;
}

/** Get string length */
static inline uint32_t vj_str_length(const VjOptString* s) {
    return s->is_small ? s->storage.small.length : s->storage.heap.length;
}

// ============================================================================
// Compact Array
// ============================================================================

/**
 * Small array optimization.
 * Arrays with <= 3 elements stored inline.
 */
#define VJ_SMALL_ARRAY_CAPACITY  3

struct VjOptArrayHeap {
    void** data;
    uint32_t length;
    uint32_t capacity;
};

struct VjOptArraySmall {
    void* data[VJ_SMALL_ARRAY_CAPACITY];
};

struct VjOptArray {
    union {
        VjOptArrayHeap heap;
        VjOptArraySmall small;
    } storage;
    uint8_t count    : 6;        // Element count (for small arrays)
    uint8_t is_small : 1;        // Small array flag
    uint8_t _pad     : 1;
};

/** Check if array uses small optimization */
static inline bool vj_arr_is_small(const VjOptArray* a) {
    return a->is_small;
}

/** Get array length */
static inline uint32_t vj_arr_length(const VjOptArray* a) {
    return a->is_small ? a->count : a->storage.heap.length;
}

// ============================================================================
// Size Analysis
// ============================================================================

/** Object size categories */
enum VjSizeCategory {
    VJ_SIZE_TINY,     // <= 16 bytes
    VJ_SIZE_SMALL,    // <= 64 bytes
    VJ_SIZE_MEDIUM,   // <= 256 bytes
    VJ_SIZE_LARGE,    // <= 4096 bytes
    VJ_SIZE_HUGE,     // > 4096 bytes
};

/** Object size statistics */
struct VjSizeInfo {
    const char* type_name;
    size_t struct_size;
    size_t aligned_size;
    size_t min_alloc;
    VjSizeCategory category;
    uint32_t padding_bytes;
    uint32_t useful_bytes;
    float efficiency;  // useful_bytes / aligned_size
};

/** Size analysis results */
struct VjSizeAnalysis {
    size_t total_types;
    size_t total_size;
    size_t total_padding;
    float average_efficiency;
    VjSizeInfo* types;
};

/**
 * Categorize object size.
 */
VjSizeCategory vj_size_categorize(size_t size);

/**
 * Get size info for a type.
 * @param type_name Human-readable type name
 * @param struct_size sizeof(type)
 * @param useful_bytes Bytes actually used for data
 * @return Size info structure
 */
VjSizeInfo vj_size_analyze(const char* type_name, size_t struct_size, 
                           size_t useful_bytes);

/**
 * Print size analysis report.
 */
void vj_size_print_analysis(const VjSizeAnalysis* analysis);

// ============================================================================
// Alignment Utilities
// ============================================================================

/**
 * Align a size up to the next multiple of alignment.
 */
static inline size_t vj_align_up(size_t size, size_t alignment) {
    return (size + alignment - 1) & ~(alignment - 1);
}

/**
 * Align a pointer up to the next multiple of alignment.
 */
static inline void* vj_align_ptr(void* ptr, size_t alignment) {
    return (void*)vj_align_up((uintptr_t)ptr, alignment);
}

/**
 * Check if size is a power of 2.
 */
namespace vj_obj_size_detail {

static inline bool is_power_of_2(size_t n) {
    return n && !(n & (n - 1));
}

/**
 * Round up to next power of 2.
 */
static inline size_t next_power_of_2(size_t n) {
    if (n <= 1) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
#if SIZE_MAX > UINT32_MAX
    n |= n >> 32;
#endif
    return n + 1;
}

}  // namespace vj_obj_size_detail

// ============================================================================
// Prefetching
// ============================================================================

/**
 * Prefetch data for reading.
 */
static inline void vj_prefetch_read(const void* ptr) {
#ifdef __GNUC__
    __builtin_prefetch(ptr, 0, 3);
#elif defined(_MSC_VER)
    _mm_prefetch((const char*)ptr, _MM_HINT_T0);
#else
    (void)ptr;
#endif
}

/**
 * Prefetch data for writing.
 */
static inline void vj_prefetch_write(void* ptr) {
#ifdef __GNUC__
    __builtin_prefetch(ptr, 1, 3);
#elif defined(_MSC_VER)
    _mm_prefetch((const char*)ptr, _MM_HINT_T0);
#else
    (void)ptr;
#endif
}

// ============================================================================
// Cache-Aligned Allocation
// ============================================================================

/**
 * Allocate cache-line aligned memory.
 */
void* vj_cache_aligned_alloc(size_t size);

/**
 * Free cache-aligned memory.
 */
void vj_cache_aligned_free(void* ptr);

#endif // VJ_OBJ_SIZE_H
