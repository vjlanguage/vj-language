#ifndef VJ_ALLOC_HPP
#define VJ_ALLOC_HPP

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <malloc.h>
#endif

#ifdef VJ_USE_MIMALLOC
#include "mimalloc.h"
#endif

#ifdef VJ_TEST_HEAP_FAILURES
// Implemented only by the VM test executable; absent from production builds.
bool vj_test_heap_should_fail(unsigned kind, size_t count, size_t size);
#endif

/*
 * Low-level heap helpers (mimalloc or libc). Distinct from vj/memory.hpp tracked
 * allocation API (vj_alloc/vj_free with size accounting).
 *
 * When VJ_USE_MIMALLOC is enabled, net_backend links mimalloc with
 * MI_MALLOC_OVERRIDE so libc malloc/free and yyjson share this heap.
 * Project-owned code should use vj_heap_* for raw heap (including arena backing
 * blocks); use vj/memory.hpp when runtime stats or the global allocator hook is
 * required. Arena bump semantics are unchanged — only block acquire/release
 * routes through this layer.
 *
 * B2-MEM-03 boundary:
 * - Utility heap (`vj_heap_*`) backs arena blocks and utility containers.
 * - Arena bump slices (`arena_alloc*`) are separate and must not be freed here.
 * - GC-managed objects (`include/vj/gc.hpp`) are owned by the runtime, not utilities.
 */
static inline void* vj_heap_alloc(size_t size) {
    size = size == 0 ? 1 : size;
#ifdef VJ_TEST_HEAP_FAILURES
    if (vj_test_heap_should_fail(0, 1, size)) return NULL;
#endif
#ifdef VJ_USE_MIMALLOC
    return mi_malloc(size);
#else
    return malloc(size);
#endif
}

static inline void* vj_heap_realloc(void* ptr, size_t size) {
    size = size == 0 ? 1 : size;
#ifdef VJ_TEST_HEAP_FAILURES
    if (vj_test_heap_should_fail(1, 1, size)) return NULL;
#endif
#ifdef VJ_USE_MIMALLOC
    return mi_realloc(ptr, size);
#else
    return realloc(ptr, size);
#endif
}

static inline void* vj_heap_calloc(size_t count, size_t size) {
    count = count == 0 ? 1 : count;
    size = size == 0 ? 1 : size;
#ifdef VJ_TEST_HEAP_FAILURES
    if (vj_test_heap_should_fail(2, count, size)) return NULL;
#endif
#ifdef VJ_USE_MIMALLOC
    return mi_calloc(count, size);
#else
    return calloc(count, size);
#endif
}

static inline void* vj_heap_aligned_alloc(size_t alignment, size_t size) {
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) return NULL;
    size = size == 0 ? alignment : size;
    size = (size + alignment - 1) & ~(alignment - 1);
#ifdef VJ_USE_MIMALLOC
    return mi_malloc_aligned(size, alignment);
#elif defined(_WIN32)
    return _aligned_malloc(size, alignment);
#else
    void* ptr = NULL;
    return posix_memalign(&ptr, alignment, size) == 0 ? ptr : NULL;
#endif
}

static inline void vj_heap_aligned_free(void* ptr) {
#if defined(VJ_USE_MIMALLOC)
    mi_free(ptr);
#elif defined(_WIN32)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

static inline void vj_heap_free(void* ptr) {
#ifdef VJ_USE_MIMALLOC
    mi_free(ptr);
#else
    free(ptr);
#endif
}

// Preserve the pointer type at C++ call sites. The C-compatible void* entry
// points remain the implementation boundary, while typed arrays no longer
// rely on an implicit multi-level-pointer conversion at every call site.
template <typename T>
static inline T* vj_heap_realloc(T* ptr, size_t size) {
    return static_cast<T*>(
        vj_heap_realloc(reinterpret_cast<void*>(ptr), size));
}

template <typename T>
static inline void vj_heap_free(T* ptr) {
    vj_heap_free(reinterpret_cast<void*>(ptr));
}

static inline char* vj_heap_strdup(const char* s) {
    if (!s) return NULL;
    size_t len = strlen(s);
    char* copy = (char*)vj_heap_alloc(len + 1);
    if (copy) memcpy(copy, s, len + 1);
    return copy;
}

static inline char* vj_heap_strndup(const char* s, size_t n) {
    if (!s) return NULL;
    char* copy = (char*)vj_heap_alloc(n + 1);
    if (copy) {
        memcpy(copy, s, n);
        copy[n] = '\0';
    }
    return copy;
}

#endif /* VJ_ALLOC_HPP */
