/**
 * @file parallel.cpp
 * @brief Implementation of parallel collections and algorithms
 */

#include "../utils/vj_alloc.hpp"
#include "vj/parallel.hpp"
#include "vj/atomics.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <pthread.h>
#include <unistd.h>

#include "runtime_callbacks.hpp"

namespace vj::runtime {


// ============================================================================
// Helpers
// ============================================================================

namespace {

size_t get_cpu_count(void) {
#ifdef _SC_NPROCESSORS_ONLN
    long const count = sysconf(_SC_NPROCESSORS_ONLN);
    return count > 0 ? (size_t)count : 4;
#elif defined(_SC_NPROCESSORS_CONF)
    long count = sysconf(_SC_NPROCESSORS_CONF);
    return count > 0 ? (size_t)count : 4;
#else
    return 4;  // Default fallback
#endif
}

size_t min_size(size_t a, size_t b) {
    return a < b ? a : b;
}

size_t max_size(size_t a, size_t b) {
    return a > b ? a : b;
}

} // namespace

// ============================================================================
// Configuration
// ============================================================================

VjParallelConfig parallel_default_config_impl(void) {
    VjParallelConfig config{};
    config.num_threads = 0;  // Auto-detect
    config.min_chunk_size = 64;
    config.max_chunk_size = 4096;
    config.work_stealing = true;
    config.use_affinity = false;
    return config;
}

// ============================================================================
// Parallel Context
// ============================================================================

namespace {

struct ThreadPool {
    // pthread types are supplied by the platform SDK's public pthread API.
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_t* threads;
    size_t num_threads;
    VjAtomicBool shutdown;
    VjAtomicSize pending_tasks;
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_mutex_t mutex;
    // NOLINTNEXTLINE(misc-include-cleaner)
    pthread_cond_t cond;
    
    // Task queue
    void** tasks;
    size_t task_capacity;
    size_t task_head;
    size_t task_tail;
};

struct ThreadTask {
    vj::runtime::VoidCallback func;
    void* arg;
};

} // namespace

namespace {

struct ThreadPool* g_pool = nullptr;
pthread_mutex_t g_pool_mutex = PTHREAD_MUTEX_INITIALIZER;

} // namespace

VjParallelContext* parallel_create_impl(VjParallelConfig config) {
    VjParallelContext* ctx = static_cast<VjParallelContext*>(vj_heap_alloc(sizeof(VjParallelContext)));
    if (!ctx) return nullptr;
    
    ctx->config = config;
    if (ctx->config.num_threads == 0) {
        ctx->config.num_threads = get_cpu_count();
    }
    
    vj_atomic_bool_init(&ctx->shutdown, false);
    vj_atomic_size_init(&ctx->active_tasks, 0);
    ctx->scheduler = nullptr;
    
    return ctx;
}

void parallel_destroy_impl(VjParallelContext* ctx) {
    if (ctx) {
        vj_atomic_bool_store(&ctx->shutdown, true, VJ_MO_RELEASE);
        vj_heap_free(ctx);
    }
}

namespace {

VjParallelContext* g_global_ctx = nullptr;
VjSpinlock g_global_ctx_lock = {};

} // namespace

VjParallelContext* parallel_global_impl(void) {
    if (!g_global_ctx) {
        vj_spinlock_lock(&g_global_ctx_lock);
        if (!g_global_ctx) {
            g_global_ctx = parallel_create_impl(parallel_default_config_impl());
        }
        vj_spinlock_unlock(&g_global_ctx_lock);
    }
    return g_global_ctx;
}

// ============================================================================
// Parallel Array
// ============================================================================

VjParallelArray* parray_create_impl(const void* data, size_t count, 
                                   size_t element_size) {
    VjParallelArray* arr = static_cast<VjParallelArray*>(vj_heap_alloc(sizeof(VjParallelArray)));
    if (!arr) return nullptr;
    
    arr->count = count;
    arr->element_size = element_size;
    arr->owned = true;
    
    if (count > 0 && data) {
        arr->data = vj_heap_alloc(count * element_size);
        if (!arr->data) {
            vj_heap_free(arr);
            return nullptr;
        }
        memcpy(arr->data, data, count * element_size);
    } else {
        arr->data = nullptr;
    }
    
    return arr;
}

VjParallelArray* parray_wrap_impl(void* data, size_t count, size_t element_size) {
    VjParallelArray* arr = static_cast<VjParallelArray*>(vj_heap_alloc(sizeof(VjParallelArray)));
    if (!arr) return nullptr;
    
    arr->data = data;
    arr->count = count;
    arr->element_size = element_size;
    arr->owned = false;
    
    return arr;
}

VjParallelArray* parray_alloc_impl(size_t count, size_t element_size) {
    VjParallelArray* arr = static_cast<VjParallelArray*>(vj_heap_alloc(sizeof(VjParallelArray)));
    if (!arr) return nullptr;
    
    arr->count = count;
    arr->element_size = element_size;
    arr->owned = true;
    
    if (count > 0) {
        arr->data = vj_heap_calloc(count, element_size);
        if (!arr->data) {
            vj_heap_free(arr);
            return nullptr;
        }
    } else {
        arr->data = nullptr;
    }
    
    return arr;
}

void parray_destroy_impl(VjParallelArray* arr) {
    if (arr) {
        if (arr->owned && arr->data) {
            vj_heap_free(arr->data);
        }
        vj_heap_free(arr);
    }
}

void* parray_get_impl(const VjParallelArray* arr, size_t index) {
    if (!arr || !arr->data || index >= arr->count) return nullptr;
    return (char*)arr->data + (index * arr->element_size);
}

void* parray_data_impl(const VjParallelArray* arr) {
    return arr ? arr->data : nullptr;
}

size_t parray_count_impl(const VjParallelArray* arr) {
    return arr ? arr->count : 0;
}

// ============================================================================
// Parallel Worker Thread Pool
// ============================================================================

struct ChunkTask {
    size_t start;
    size_t end;
    void* input;
    void* output;
    size_t element_size;
    void* func;
    void* user_data;
    VjAtomicBool* done;
};

// Simple parallel execution using chunking
struct ParallelChunk {
    vj::runtime::ChunkCallback chunk_func;
    void* ctx;
    size_t start;
    size_t end;
};

namespace {

void* worker_thread(void* arg) {
    ParallelChunk const* chunk = static_cast<ParallelChunk*>(arg);
    chunk->chunk_func(chunk->start, chunk->end, chunk->ctx);
    return nullptr;
}

void parallel_execute_chunks(VjParallelContext* ctx,
                                     size_t total,
                                     vj::runtime::ChunkCallback chunk_func,
                                     void* chunk_ctx) {
    if (total == 0) return;
    
    size_t num_threads = ctx->config.num_threads;
    if (num_threads <= 1 || total < ctx->config.min_chunk_size) {
        // Sequential fallback
        chunk_func(0, total, chunk_ctx);
        return;
    }
    
    // Limit threads to reasonable number
    num_threads = min_size(num_threads, total / ctx->config.min_chunk_size);
    num_threads = max_size(num_threads, 1);
    
    size_t chunk_size = (total + num_threads - 1) / num_threads;
    chunk_size = min_size(chunk_size, ctx->config.max_chunk_size);
    chunk_size = max_size(chunk_size, ctx->config.min_chunk_size);

    size_t const actual_chunks = (total + chunk_size - 1) / chunk_size;

    if (actual_chunks <= 1) {
        chunk_func(0, total, chunk_ctx);
        return;
    }
    
    ParallelChunk* chunks = static_cast<ParallelChunk*>(vj_heap_alloc(actual_chunks * sizeof(ParallelChunk)));
    pthread_t* threads = static_cast<pthread_t*>(vj_heap_alloc((actual_chunks - 1) * sizeof(pthread_t)));
    
    if (!chunks || !threads) {
        chunk_func(0, total, chunk_ctx);
        vj_heap_free(chunks);
        vj_heap_free(reinterpret_cast<void*>(threads));
        return;
    }
    
    // Set up chunks
    for (size_t i = 0; i < actual_chunks; i++) {
        chunks[i].chunk_func = chunk_func;
        chunks[i].ctx = chunk_ctx;
        chunks[i].start = i * chunk_size;
        chunks[i].end = min_size((i + 1) * chunk_size, total);
    }
    
    // Launch worker threads for all chunks except the last
    for (size_t i = 0; i < actual_chunks - 1; i++) {
        pthread_create(&threads[i], nullptr, worker_thread, &chunks[i]);
    }
    
    // Execute last chunk in main thread
    chunk_func(chunks[actual_chunks - 1].start, 
               chunks[actual_chunks - 1].end,
               chunk_ctx);
    
    // Wait for workers
    for (size_t i = 0; i < actual_chunks - 1; i++) {
        pthread_join(threads[i], nullptr);
    }
    
    vj_heap_free(chunks);
    vj_heap_free(reinterpret_cast<void*>(threads));
}

// ============================================================================
// Parallel Map
// ============================================================================

struct MapContext {
    const VjParallelArray* input;
    VjParallelArray* output;
    VjMapFn* func;
    void* user_data;
};

void map_chunk(size_t start, size_t end, void* ctx) {
    MapContext const* mc = static_cast<MapContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        void* in = parray_get_impl(mc->input, i);
        void* out = parray_get_impl(mc->output, i);
        mc->func(in, out, mc->user_data);
    }
}

struct MapInplaceContext {
    VjParallelArray* arr;
    VjMapFn* func;
    void* user_data;
};

} // namespace

bool parallel_map_impl(VjParallelContext* ctx,
                     const VjParallelArray* input,
                     VjParallelArray* output,
                     VjMapFn* func,
                     void* user_data) {
    if (!ctx || !input || !output || !func) return false;
    if (input->count != output->count) return false;

    MapContext mc = {
        .input = input,
        .output = output,
        .func = func,
        .user_data = user_data
    };

    parallel_execute_chunks(ctx, input->count, map_chunk, &mc);
    return true;
}

namespace {

void map_inplace_chunk(size_t start, size_t end, void* ctx) {
    MapInplaceContext const* mc = static_cast<MapInplaceContext*>(ctx);
    char temp[256];  // Stack buffer for small elements
    void* temp_ptr = mc->arr->element_size <= sizeof(temp) 
                     ? temp 
                     : vj_heap_alloc(mc->arr->element_size);
    
    for (size_t i = start; i < end; i++) {
        void* elem = parray_get_impl(mc->arr, i);
        mc->func(elem, temp_ptr, mc->user_data);
        memcpy(elem, temp_ptr, mc->arr->element_size);
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
}

} // namespace

bool parallel_map_inplace_impl(VjParallelContext* ctx,
                              VjParallelArray* arr,
                              VjMapFn* func,
                              void* user_data) {
    if (!ctx || !arr || !func) return false;
    
    MapInplaceContext mc = {
        .arr = arr,
        .func = func,
        .user_data = user_data
    };
    
    parallel_execute_chunks(ctx, arr->count, map_inplace_chunk, &mc);
    return true;
}

// ============================================================================
// Parallel Filter
// ============================================================================

struct FilterContext {
    const VjParallelArray* input;
    VjFilterFn* predicate;
    void* user_data;
    VjAtomicSize count;
    bool* flags;
};

namespace {

void filter_mark_chunk(size_t start, size_t end, void* ctx) {
    FilterContext* fc = static_cast<FilterContext*>(ctx);
    size_t local_count = 0;
    
    for (size_t i = start; i < end; i++) {
        const void* elem = parray_get_impl(fc->input, i);
        fc->flags[i] = fc->predicate(elem, fc->user_data);
        if (fc->flags[i]) local_count++;
    }
    
    vj_atomic_size_fetch_add(&fc->count, local_count, VJ_MO_RELAXED);
}

} // namespace

VjParallelArray* parallel_filter_impl(VjParallelContext* ctx,
                                     const VjParallelArray* input,
                                     VjFilterFn* predicate,
                                     void* user_data) {
    if (!ctx || !input || !predicate) return nullptr;

    size_t const n = input->count;
    if (n == 0) return parray_alloc_impl(0, input->element_size);
    
    // Phase 1: Mark matching elements
    bool* flags = static_cast<bool*>(vj_heap_calloc(n, sizeof(bool)));
    if (!flags) return nullptr;
    
    FilterContext fc{};
    fc.input = input;
    fc.predicate = predicate;
    fc.user_data = user_data;
    fc.flags = flags;
    vj_atomic_size_init(&fc.count, 0);
    
    parallel_execute_chunks(ctx, n, filter_mark_chunk, &fc);
    
    // Phase 2: Compact (sequential, but could be parallelized with prefix sum)
    size_t const result_count = vj_atomic_size_load(&fc.count, VJ_MO_RELAXED);
    VjParallelArray* result = parray_alloc_impl(result_count, input->element_size);
    
    if (result) {
        size_t j = 0;
        for (size_t i = 0; i < n && j < result_count; i++) {
            if (flags[i]) {
                void const* src = parray_get_impl(input, i);
                void* dst = parray_get_impl(result, j);
                memcpy(dst, src, input->element_size);
                j++;
            }
        }
    }
    
    vj_heap_free(flags);
    return result;
}

struct CountContext {
    const VjParallelArray* input;
    VjFilterFn* predicate;
    void* user_data;
    VjAtomicSize* count;
};

namespace {

void count_chunk(size_t start, size_t end, void* c) {
    CountContext const* ctx2 = static_cast<CountContext*>(c);
    size_t local = 0;
    for (size_t i = start; i < end; i++) {
        if (ctx2->predicate(parray_get_impl(ctx2->input, i), ctx2->user_data)) {
            local++;
        }
    }
    vj_atomic_size_fetch_add(ctx2->count, local, VJ_MO_RELAXED);
}

} // namespace

size_t parallel_count_if_impl(VjParallelContext* ctx,
                            const VjParallelArray* input,
                            VjFilterFn* predicate,
                            void* user_data) {
    if (!ctx || !input || !predicate) return 0;
    
    VjAtomicSize count;
    vj_atomic_size_init(&count, 0);
    
    CountContext cc = {
        .input = input,
        .predicate = predicate,
        .user_data = user_data,
        .count = &count
    };
    
    parallel_execute_chunks(ctx, input->count, count_chunk, &cc);
    return vj_atomic_size_load(&count, VJ_MO_RELAXED);
}

// ============================================================================
// Parallel Reduce
// ============================================================================

struct ReduceContext {
    const VjParallelArray* input;
    VjReduceFn* func;
    void* user_data;
    void* partial_results;
    size_t element_size;
    size_t num_chunks;
};

namespace {

void reduce_chunk(size_t start, size_t end, void* ctx) {
    ReduceContext const* rc = static_cast<ReduceContext*>(ctx);
    if (start >= end) return;
    
    // Find which chunk this is
    size_t const chunk_id = start / ((rc->input->count + rc->num_chunks - 1) / rc->num_chunks);
    void* result = (char*)rc->partial_results + (chunk_id * rc->element_size);

    // Start with first element
    memcpy(result, parray_get_impl(rc->input, start), rc->element_size);
    
    // Reduce rest
    char temp[256];
    void* temp_ptr = rc->element_size <= sizeof(temp) 
                     ? temp 
                     : vj_heap_alloc(rc->element_size);
    
    for (size_t i = start + 1; i < end; i++) {
        const void* elem = parray_get_impl(rc->input, i);
        rc->func(result, elem, temp_ptr, rc->user_data);
        memcpy(result, temp_ptr, rc->element_size);
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
}

} // namespace

bool parallel_reduce_impl(VjParallelContext* ctx,
                        const VjParallelArray* input,
                        const void* initial,
                        void* result,
                        VjReduceFn* func,
                        void* user_data) {
    if (!ctx || !input || !result || !func) return false;
    
    if (input->count == 0) {
        if (initial) {
            memcpy(result, initial, input->element_size);
        }
        return true;
    }

    size_t num_chunks =
        min_size(ctx->config.num_threads, (input->count / ctx->config.min_chunk_size) + 1);
    num_chunks = max_size(num_chunks, 1);

    void* partials = vj_heap_alloc(num_chunks * input->element_size);
    if (!partials) return false;
    
    ReduceContext rc = {
        .input = input,
        .func = func,
        .user_data = user_data,
        .partial_results = partials,
        .element_size = input->element_size,
        .num_chunks = num_chunks
    };
    
    parallel_execute_chunks(ctx, input->count, reduce_chunk, &rc);
    
    // Combine partial results sequentially
    if (initial) {
        memcpy(result, initial, input->element_size);
        for (size_t i = 0; i < num_chunks; i++) {
            void const* partial = (char*)partials + (i * input->element_size);
            char temp[256];
            void* temp_ptr = input->element_size <= sizeof(temp) ? temp : vj_heap_alloc(input->element_size);
            func(result, partial, temp_ptr, user_data);
            memcpy(result, temp_ptr, input->element_size);
            if (temp_ptr != temp) vj_heap_free(temp_ptr);
        }
    } else {
        memcpy(result, partials, input->element_size);
        for (size_t i = 1; i < num_chunks; i++) {
            void const* partial = (char*)partials + (i * input->element_size);
            char temp[256];
            void* temp_ptr = input->element_size <= sizeof(temp) ? temp : vj_heap_alloc(input->element_size);
            func(result, partial, temp_ptr, user_data);
            memcpy(result, temp_ptr, input->element_size);
            if (temp_ptr != temp) vj_heap_free(temp_ptr);
        }
    }
    
    vj_heap_free(partials);
    return true;
}

// ============================================================================
// Parallel ForEach
// ============================================================================

struct ForEachContext {
    VjParallelArray* arr;
    VjForEachFn* func;
    void* user_data;
};

namespace {

void foreach_chunk(size_t start, size_t end, void* ctx) {
    ForEachContext const* fc = static_cast<ForEachContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        void* elem = parray_get_impl(fc->arr, i);
        fc->func(elem, i, fc->user_data);
    }
}

} // namespace

bool parallel_foreach_impl(VjParallelContext* ctx,
                          VjParallelArray* arr,
                          VjForEachFn* func,
                          void* user_data) {
    if (!ctx || !arr || !func) return false;
    
    ForEachContext fc = {
        .arr = arr,
        .func = func,
        .user_data = user_data
    };
    
    parallel_execute_chunks(ctx, arr->count, foreach_chunk, &fc);
    return true;
}

struct ForContext {
    vj::runtime::IndexCallback func;
    void* user_data;
    size_t offset;
};

namespace {

void for_chunk(size_t start, size_t end, void* ctx) {
    ForContext const* fc = static_cast<ForContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        fc->func(fc->offset + i, fc->user_data);
    }
}

} // namespace

bool parallel_for_impl(VjParallelContext* ctx,
                      size_t start, size_t end,
                      void (*func)(size_t index, void* user_data),
                      void* user_data) {
    if (!ctx || !func || end <= start) return false;
    
    ForContext fc = {
        .func = func,
        .user_data = user_data,
        .offset = start
    };
    
    parallel_execute_chunks(ctx, end - start, for_chunk, &fc);
    return true;
}

// ============================================================================
// Parallel Sort (Parallel Merge Sort)
// ============================================================================

struct SortContext {
    void* data;
    void* temp;
    size_t element_size;
    VjCompareFn* compare;
    void* user_data;
};

namespace {

void insertion_sort(void* data, size_t count, size_t elem_size,
                           VjCompareFn* cmp, void* user_data) {
    char* arr = static_cast<char*>(data);
    char temp[256];
    void* temp_ptr = elem_size <= sizeof(temp) ? temp : vj_heap_alloc(elem_size);
    
    for (size_t i = 1; i < count; i++) {
        memcpy(temp_ptr, arr + (i * elem_size), elem_size);
        size_t j = i;
        while (j > 0 && cmp(arr + ((j - 1) * elem_size), temp_ptr, user_data) > 0) {
            memcpy(arr + (j * elem_size), arr + ((j - 1) * elem_size), elem_size);
            j--;
        }
        memcpy(arr + (j * elem_size), temp_ptr, elem_size);
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
}

void merge(void* dest, const void* left, size_t left_count,
                  const void* right, size_t right_count,
                  size_t elem_size, VjCompareFn* cmp, void* user_data) {
    const char* l = static_cast<const char*>(left);
    const char* r = static_cast<const char*>(right);
    char* d = static_cast<char*>(dest);

    size_t i = 0;
    size_t j = 0;
    size_t k = 0;
    while (i < left_count && j < right_count) {
        if (cmp(l + (i * elem_size), r + (j * elem_size), user_data) <= 0) {
            memcpy(d + (k * elem_size), l + (i * elem_size), elem_size);
            i++;
        } else {
            memcpy(d + (k * elem_size), r + (j * elem_size), elem_size);
            j++;
        }
        k++;
    }
    
    while (i < left_count) {
        memcpy(d + (k * elem_size), l + (i * elem_size), elem_size);
        i++; k++;
    }
    
    while (j < right_count) {
        memcpy(d + (k * elem_size), r + (j * elem_size), elem_size);
        j++; k++;
    }
}

void merge_sort_recursive(char* data, char* temp, size_t count,
                                  size_t elem_size, VjCompareFn* cmp,
                                  void* user_data) {
    if (count <= 32) {
        insertion_sort(data, count, elem_size, cmp, user_data);
        return;
    }

    size_t const mid = count / 2;

    merge_sort_recursive(data, temp, mid, elem_size, cmp, user_data);
    merge_sort_recursive(data + (mid * elem_size), temp + (mid * elem_size), count - mid, elem_size,
                         cmp, user_data);

    merge(temp, data, mid, data + (mid * elem_size), count - mid, elem_size, cmp, user_data);
    memcpy(data, temp, count * elem_size);
}

// Helper structs for parallel merge sort
struct ParallelSortChunkCtx {
    char* data;
    char* temp;
    size_t count;
    size_t elem_size;
    VjCompareFn* cmp;
    void* user_data;
};

struct ParallelMergeCtx {
    char* src;
    char* dst;
    size_t left_start;
    size_t left_count;
    size_t right_start;
    size_t right_count;
    size_t elem_size;
    VjCompareFn* cmp;
    void* user_data;
};

void* parallel_sort_chunk_worker(void* arg) {
    ParallelSortChunkCtx const* sc = static_cast<ParallelSortChunkCtx*>(arg);
    merge_sort_recursive(sc->data, sc->temp, sc->count, 
                        sc->elem_size, sc->cmp, sc->user_data);
    return nullptr;
}

void* parallel_merge_worker(void* arg) {
    ParallelMergeCtx const* mc = static_cast<ParallelMergeCtx*>(arg);
    merge(mc->dst + (mc->left_start * mc->elem_size), mc->src + (mc->left_start * mc->elem_size),
          mc->left_count, mc->src + (mc->right_start * mc->elem_size), mc->right_count,
          mc->elem_size, mc->cmp, mc->user_data);
    return nullptr;
}

bool sort_parallel_chunks(VjParallelArray* arr, void* temp, size_t num_chunks,
                          size_t chunk_size, VjCompareFn* compare, void* user_data) {
    ParallelSortChunkCtx* chunk_ctxs = static_cast<ParallelSortChunkCtx*>(
        vj_heap_alloc(num_chunks * sizeof(ParallelSortChunkCtx)));
    pthread_t* sort_threads = static_cast<pthread_t*>(
        vj_heap_alloc(num_chunks * sizeof(pthread_t)));
    if (!chunk_ctxs || !sort_threads) {
        vj_heap_free(chunk_ctxs);
        vj_heap_free(reinterpret_cast<void*>(sort_threads));
        return false;
    }

    for (size_t i = 0; i < num_chunks; ++i) {
        size_t const start = i * chunk_size;
        size_t const count = min_size(chunk_size, arr->count - start);
        chunk_ctxs[i].data = static_cast<char*>(arr->data) + (start * arr->element_size);
        chunk_ctxs[i].temp = static_cast<char*>(temp) + (start * arr->element_size);
        chunk_ctxs[i].count = count;
        chunk_ctxs[i].elem_size = arr->element_size;
        chunk_ctxs[i].cmp = compare;
        chunk_ctxs[i].user_data = user_data;
        if (i < num_chunks - 1) {
            pthread_create(&sort_threads[i], nullptr, parallel_sort_chunk_worker, &chunk_ctxs[i]);
        }
    }

    merge_sort_recursive(chunk_ctxs[num_chunks - 1].data,
                         chunk_ctxs[num_chunks - 1].temp,
                         chunk_ctxs[num_chunks - 1].count,
                         arr->element_size, compare, user_data);
    for (size_t i = 0; i < num_chunks - 1; ++i) {
        pthread_join(sort_threads[i], nullptr);
    }

    vj_heap_free(chunk_ctxs);
    vj_heap_free(reinterpret_cast<void*>(sort_threads));
    return true;
}

bool merge_parallel_chunks(VjParallelArray* arr, void* temp, size_t num_chunks,
                           size_t chunk_size, VjCompareFn* compare, void* user_data) {
    size_t* chunk_starts = static_cast<size_t*>(
        vj_heap_alloc((num_chunks + 1) * sizeof(size_t)));
    size_t* chunk_lens = static_cast<size_t*>(vj_heap_alloc(num_chunks * sizeof(size_t)));
    if (!chunk_starts || !chunk_lens) {
        vj_heap_free(chunk_starts);
        vj_heap_free(chunk_lens);
        return false;
    }

    for (size_t i = 0; i < num_chunks; ++i) {
        chunk_starts[i] = i * chunk_size;
        chunk_lens[i] = min_size(chunk_size, arr->count - chunk_starts[i]);
    }
    chunk_starts[num_chunks] = arr->count;

    char* src = static_cast<char*>(arr->data);
    char* dst = static_cast<char*>(temp);
    while (num_chunks > 1) {
        size_t const pairs = num_chunks / 2;
        size_t const new_chunks = (num_chunks + 1) / 2;
        ParallelMergeCtx* merge_ctxs = static_cast<ParallelMergeCtx*>(
            vj_heap_alloc(pairs * sizeof(ParallelMergeCtx)));
        pthread_t* merge_threads = static_cast<pthread_t*>(
            vj_heap_alloc(pairs * sizeof(pthread_t)));
        if (!merge_ctxs || !merge_threads) {
            vj_heap_free(merge_ctxs);
            vj_heap_free(reinterpret_cast<void*>(merge_threads));
            break;
        }

        for (size_t i = 0; i < pairs; ++i) {
            size_t const left_idx = i * 2;
            size_t const right_idx = left_idx + 1;
            merge_ctxs[i].src = src;
            merge_ctxs[i].dst = dst;
            merge_ctxs[i].left_start = chunk_starts[left_idx];
            merge_ctxs[i].left_count = chunk_lens[left_idx];
            merge_ctxs[i].right_start = chunk_starts[right_idx];
            merge_ctxs[i].right_count = chunk_lens[right_idx];
            merge_ctxs[i].elem_size = arr->element_size;
            merge_ctxs[i].cmp = compare;
            merge_ctxs[i].user_data = user_data;
            if (i < pairs - 1) {
                pthread_create(&merge_threads[i], nullptr, parallel_merge_worker,
                               &merge_ctxs[i]);
            }
        }

        parallel_merge_worker(&merge_ctxs[pairs - 1]);
        for (size_t i = 0; i < pairs - 1; ++i) {
            pthread_join(merge_threads[i], nullptr);
        }

        if (num_chunks % 2 == 1) {
            size_t const last_idx = num_chunks - 1;
            memcpy(dst + (chunk_starts[last_idx] * arr->element_size),
                   src + (chunk_starts[last_idx] * arr->element_size),
                   chunk_lens[last_idx] * arr->element_size);
        }

        for (size_t i = 0; i < new_chunks; ++i) {
            size_t const left_idx = i * 2;
            chunk_starts[i] = chunk_starts[left_idx];
            chunk_lens[i] = chunk_lens[left_idx];
            if (left_idx + 1 < num_chunks) {
                chunk_lens[i] += chunk_lens[left_idx + 1];
            }
        }
        num_chunks = new_chunks;
        char* const swap = src;
        src = dst;
        dst = swap;
        vj_heap_free(merge_ctxs);
        vj_heap_free(reinterpret_cast<void*>(merge_threads));
    }

    if (src != static_cast<char*>(arr->data)) {
        memcpy(arr->data, src, arr->count * arr->element_size);
    }
    vj_heap_free(chunk_starts);
    vj_heap_free(chunk_lens);
    return true;
}

} // namespace

bool parallel_sort_impl(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       VjCompareFn* compare,
                       void* user_data) {
    if (!ctx || !arr || !compare) return false;
    if (arr->count <= 1) return true;

    void* temp = vj_heap_alloc(arr->count * arr->element_size);
    if (!temp) return false;

    size_t num_threads = ctx->config.num_threads;
    if (num_threads == 0) num_threads = get_cpu_count();
    size_t num_chunks = min_size(num_threads, arr->count / 32);
    num_chunks = max_size(num_chunks, 1);
    size_t const chunk_size = (arr->count + num_chunks - 1) / num_chunks;

    if (!sort_parallel_chunks(arr, temp, num_chunks, chunk_size, compare, user_data) ||
        !merge_parallel_chunks(arr, temp, num_chunks, chunk_size, compare, user_data)) {
        vj_heap_free(temp);
        return false;
    }
    vj_heap_free(temp);
    return true;
}

bool parallel_stable_sort_impl(VjParallelContext* ctx,
                              VjParallelArray* arr,
                              VjCompareFn* compare,
                              void* user_data) {
    // Merge sort is already stable
    return parallel_sort_impl(ctx, arr, compare, user_data);
}

struct IsSortedContext {
    const VjParallelArray* arr;
    VjCompareFn* compare;
    void* user_data;
    VjAtomicBool sorted;
};

namespace {

void is_sorted_chunk(size_t start, size_t end, void* ctx) {
    IsSortedContext* isc = static_cast<IsSortedContext*>(ctx);
    
    if (!vj_atomic_bool_load(&isc->sorted, VJ_MO_RELAXED)) return;
    
    for (size_t i = start + 1; i < end; i++) {
        const void* prev = parray_get_impl(isc->arr, i - 1);
        const void* curr = parray_get_impl(isc->arr, i);
        if (isc->compare(prev, curr, isc->user_data) > 0) {
            vj_atomic_bool_store(&isc->sorted, false, VJ_MO_RELAXED);
            return;
        }
    }
}

} // namespace

bool parallel_is_sorted_impl(VjParallelContext* ctx,
                            const VjParallelArray* arr,
                            VjCompareFn* compare,
                            void* user_data) {
    if (!ctx || !arr || !compare) return false;
    if (arr->count <= 1) return true;
    
    IsSortedContext isc{};
    isc.arr = arr;
    isc.compare = compare;
    isc.user_data = user_data;
    vj_atomic_bool_init(&isc.sorted, true);
    
    parallel_execute_chunks(ctx, arr->count, is_sorted_chunk, &isc);
    return vj_atomic_bool_load(&isc.sorted, VJ_MO_RELAXED);
}

// ============================================================================
// Parallel Search
// ============================================================================

struct FindContext {
    const VjParallelArray* arr;
    VjFilterFn* predicate;
    void* user_data;
    VjAtomicSize found_index;
};

namespace {

void find_chunk(size_t start, size_t end, void* ctx) {
    FindContext* fc = static_cast<FindContext*>(ctx);
    
    // Check if already found
    if (vj_atomic_size_load(&fc->found_index, VJ_MO_RELAXED) != SIZE_MAX) return;
    
    for (size_t i = start; i < end; i++) {
        if (vj_atomic_size_load(&fc->found_index, VJ_MO_RELAXED) != SIZE_MAX) return;
        
        if (fc->predicate(parray_get_impl(fc->arr, i), fc->user_data)) {
            // CAS to claim this as the found index
            size_t expected = SIZE_MAX;
            vj_atomic_size_compare_exchange_strong(&fc->found_index, &expected, i,
                                                    VJ_MO_RELAXED, VJ_MO_RELAXED);
            return;
        }
    }
}

} // namespace

size_t parallel_find_if_impl(VjParallelContext* ctx,
                            const VjParallelArray* arr,
                            VjFilterFn* predicate,
                            void* user_data) {
    if (!ctx || !arr || !predicate) return SIZE_MAX;
    
    FindContext fc{};
    fc.arr = arr;
    fc.predicate = predicate;
    fc.user_data = user_data;
    vj_atomic_size_init(&fc.found_index, SIZE_MAX);
    
    parallel_execute_chunks(ctx, arr->count, find_chunk, &fc);
    return vj_atomic_size_load(&fc.found_index, VJ_MO_RELAXED);
}

bool parallel_any_of_impl(VjParallelContext* ctx,
                         const VjParallelArray* arr,
                         VjFilterFn* predicate,
                         void* user_data) {
    return parallel_find_if_impl(ctx, arr, predicate, user_data) != SIZE_MAX;
}

struct AllContext {
    const VjParallelArray* arr;
    VjFilterFn* predicate;
    void* user_data;
    VjAtomicBool all_match;
};

namespace {

void all_chunk(size_t start, size_t end, void* ctx) {
    AllContext* ac = static_cast<AllContext*>(ctx);
    
    if (!vj_atomic_bool_load(&ac->all_match, VJ_MO_RELAXED)) return;
    
    for (size_t i = start; i < end; i++) {
        if (!ac->predicate(parray_get_impl(ac->arr, i), ac->user_data)) {
            vj_atomic_bool_store(&ac->all_match, false, VJ_MO_RELAXED);
            return;
        }
    }
}

} // namespace

bool parallel_all_of_impl(VjParallelContext* ctx,
                         const VjParallelArray* arr,
                         VjFilterFn* predicate,
                         void* user_data) {
    if (!ctx || !arr || !predicate) return false;
    if (arr->count == 0) return true;
    
    AllContext ac{};
    ac.arr = arr;
    ac.predicate = predicate;
    ac.user_data = user_data;
    vj_atomic_bool_init(&ac.all_match, true);
    
    parallel_execute_chunks(ctx, arr->count, all_chunk, &ac);
    return vj_atomic_bool_load(&ac.all_match, VJ_MO_RELAXED);
}

bool parallel_none_of_impl(VjParallelContext* ctx,
                          const VjParallelArray* arr,
                          VjFilterFn* predicate,
                          void* user_data) {
    return !parallel_any_of_impl(ctx, arr, predicate, user_data);
}

// ============================================================================
// Parallel Generate
// ============================================================================

struct GenerateContext {
    VjParallelArray* arr;
    VjGenerateFn* generator;
    void* user_data;
};

namespace {

void generate_chunk(size_t start, size_t end, void* ctx) {
    GenerateContext const* gc = static_cast<GenerateContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        void* elem = parray_get_impl(gc->arr, i);
        gc->generator(i, elem, gc->user_data);
    }
}

} // namespace

bool parallel_generate_impl(VjParallelContext* ctx,
                           VjParallelArray* arr,
                           VjGenerateFn* generator,
                           void* user_data) {
    if (!ctx || !arr || !generator) return false;
    
    GenerateContext gc = {
        .arr = arr,
        .generator = generator,
        .user_data = user_data
    };
    
    parallel_execute_chunks(ctx, arr->count, generate_chunk, &gc);
    return true;
}

struct FillContext {
    VjParallelArray* arr;
    const void* value;
};

namespace {

void fill_chunk(size_t start, size_t end, void* ctx) {
    FillContext const* fc = static_cast<FillContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        void* elem = parray_get_impl(fc->arr, i);
        memcpy(elem, fc->value, fc->arr->element_size);
    }
}

} // namespace

bool parallel_fill_impl(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       const void* value) {
    if (!ctx || !arr || !value) return false;
    
    FillContext fc = {
        .arr = arr,
        .value = value
    };
    
    parallel_execute_chunks(ctx, arr->count, fill_chunk, &fc);
    return true;
}

struct IotaContext {
    int64_t* data;
    int64_t start;
};

namespace {

void iota_chunk(size_t start, size_t end, void* ctx) {
    IotaContext const* ic = static_cast<IotaContext*>(ctx);
    for (size_t i = start; i < end; i++) {
        ic->data[i] = ic->start + (int64_t)i;
    }
}

} // namespace

bool parallel_iota_impl(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       int64_t start) {
    if (!ctx || !arr) return false;
    if (arr->element_size != sizeof(int64_t)) return false;
    
    IotaContext ic{};
    ic.data = static_cast<int64_t*>(arr->data);
    ic.start = start;
    
    parallel_execute_chunks(ctx, arr->count, iota_chunk, &ic);
    return true;
}

// ============================================================================
// Range Operations
// ============================================================================

VjParallelRange range_impl(size_t start, size_t end) {
    VjParallelRange range{}; range.start = start; range.end = end; range.step = 1; return range;
}

VjParallelRange range_step_impl(size_t start, size_t end, size_t step) {
    VjParallelRange range{}; range.start = start; range.end = end; range.step = step; return range;
}

size_t range_split_impl(VjParallelRange range, size_t num_chunks,
                      VjParallelRange* chunks) {
    if (!chunks || num_chunks == 0) return 0;

    size_t const total = (range.end - range.start + range.step - 1) / range.step;
    size_t const chunk_size = (total + num_chunks - 1) / num_chunks;

    size_t actual_chunks = 0;
    size_t pos = range.start;
    
    for (size_t i = 0; i < num_chunks && pos < range.end; i++) {
        chunks[i].start = pos;
        chunks[i].end = min_size(pos + (chunk_size * range.step), range.end);
        chunks[i].step = range.step;
        pos = chunks[i].end;
        actual_chunks++;
    }
    
    return actual_chunks;
}

// ============================================================================
// Parallel Numeric Operations
// ============================================================================

struct SumI64Context {
    const int64_t* data;
    VjAtomicInt64* result;
};

namespace {

void sum_i64_chunk(size_t start, size_t end, void* ctx) {
    SumI64Context const* sc = static_cast<SumI64Context*>(ctx);
    int64_t local_sum = 0;
    for (size_t i = start; i < end; i++) {
        local_sum += sc->data[i];
    }
    vj_atomic_int64_fetch_add(sc->result, local_sum, VJ_MO_RELAXED);
}

} // namespace

int64_t parallel_sum_i64_impl(VjParallelContext* ctx, const int64_t* data,
                             size_t count) {
    if (!ctx || !data || count == 0) return 0;
    
    VjAtomicInt64 result;
    vj_atomic_int64_init(&result, 0);
    
    SumI64Context sc = {
        .data = data,
        .result = &result
    };
    
    parallel_execute_chunks(ctx, count, sum_i64_chunk, &sc);
    return vj_atomic_int64_load(&result, VJ_MO_RELAXED);
}

double parallel_sum_f64_impl(VjParallelContext* ctx, const double* data,
                            size_t count) {
    if (!ctx || !data || count == 0) return 0.0;
    
    // For doubles, we need thread-local sums then combine
    // Simplified: sequential for now
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += data[i];
    }
    return sum;
}

int64_t parallel_min_i64_impl(VjParallelContext* ctx, const int64_t* data,
                             size_t count) {
    if (!ctx || !data || count == 0) return 0;

    int64_t result = data[0];
    for (size_t i = 1; i < count; i++) {
        result = std::min(data[i], result);
    }
    return result;
}

int64_t parallel_max_i64_impl(VjParallelContext* ctx, const int64_t* data,
                             size_t count) {
    if (!ctx || !data || count == 0) return 0;

    int64_t result = data[0];
    for (size_t i = 1; i < count; i++) {
        result = std::max(data[i], result);
    }
    return result;
}

double parallel_dot_product_impl(VjParallelContext* ctx,
                                const double* a, const double* b,
                                size_t count) {
    if (!ctx || !a || !b || count == 0) return 0.0;
    
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

// ============================================================================
// Pipeline
// ============================================================================

VjPipeline* pipeline_create_impl(void) {
    VjPipeline* pipeline = static_cast<VjPipeline*>(vj_heap_alloc(sizeof(VjPipeline)));
    if (!pipeline) return nullptr;
    
    pipeline->stages = nullptr;
    pipeline->stage_count = 0;
    pipeline->capacity = 0;
    
    return pipeline;
}

namespace {

bool pipeline_grow(VjPipeline* pipeline) {
    size_t const new_cap = pipeline->capacity == 0 ? 4 : pipeline->capacity * 2;
    VjPipelineStage* new_stages = static_cast<VjPipelineStage*>(vj_heap_realloc(pipeline->stages, 
                                           new_cap * sizeof(VjPipelineStage)));
    if (!new_stages) return false;
    
    pipeline->stages = new_stages;
    pipeline->capacity = new_cap;
    return true;
}

} // namespace

bool pipeline_add_map_impl(VjPipeline* pipeline, VjMapFn* func,
                          size_t output_size, void* user_data) {
    if (!pipeline || !func) return false;
    
    if (pipeline->stage_count >= pipeline->capacity) {
        if (!pipeline_grow(pipeline)) return false;
    }
    
    VjPipelineStage* stage = &pipeline->stages[pipeline->stage_count++];
    stage->type = VJ_PIPELINE_MAP;
    stage->func.map = func;
    stage->user_data = user_data;
    stage->output_element_size = output_size;
    
    return true;
}

bool pipeline_add_filter_impl(VjPipeline* pipeline, VjFilterFn* func,
                             void* user_data) {
    if (!pipeline || !func) return false;
    
    if (pipeline->stage_count >= pipeline->capacity) {
        if (!pipeline_grow(pipeline)) return false;
    }
    
    VjPipelineStage* stage = &pipeline->stages[pipeline->stage_count++];
    stage->type = VJ_PIPELINE_FILTER;
    stage->func.filter = func;
    stage->user_data = user_data;
    stage->output_element_size = 0;
    
    return true;
}

bool pipeline_add_foreach_impl(VjPipeline* pipeline, VjForEachFn* func,
                              void* user_data) {
    if (!pipeline || !func) return false;
    
    if (pipeline->stage_count >= pipeline->capacity) {
        if (!pipeline_grow(pipeline)) return false;
    }
    
    VjPipelineStage* stage = &pipeline->stages[pipeline->stage_count++];
    stage->type = VJ_PIPELINE_FOREACH;
    stage->func.foreach = func;
    stage->user_data = user_data;
    stage->output_element_size = 0;
    
    return true;
}

VjParallelArray* pipeline_execute_impl(VjPipeline* pipeline,
                                      VjParallelContext* ctx,
                                      const VjParallelArray* input) {
    if (!pipeline || !ctx || !input) return nullptr;
    
    VjParallelArray* current = parray_create_impl(input->data, input->count,
                                                 input->element_size);
    if (!current) return nullptr;
    
    for (size_t i = 0; i < pipeline->stage_count; i++) {
        VjPipelineStage const* stage = &pipeline->stages[i];
        VjParallelArray* next = nullptr;
        
        switch (stage->type) {
            case VJ_PIPELINE_MAP: {
                next = parray_alloc_impl(current->count, stage->output_element_size);
                if (!next) goto error;
                parallel_map_impl(ctx, current, next, stage->func.map, stage->user_data);
                parray_destroy_impl(current);
                current = next;
                break;
            }
            
            case VJ_PIPELINE_FILTER: {
                next = parallel_filter_impl(ctx, current, stage->func.filter, 
                                          stage->user_data);
                if (!next) goto error;
                parray_destroy_impl(current);
                current = next;
                break;
            }
            
            case VJ_PIPELINE_FOREACH: {
                parallel_foreach_impl(ctx, current, stage->func.foreach, stage->user_data);
                break;
            }
            
            case VJ_PIPELINE_REDUCE:
                // Not supported in pipeline
                break;
        }
    }
    
    return current;
    
error:
    parray_destroy_impl(current);
    return nullptr;
}

void pipeline_destroy_impl(VjPipeline* pipeline) {
    if (pipeline) {
        vj_heap_free(pipeline->stages);
        vj_heap_free(pipeline);
    }
}

// ============================================================================
// Parallel Copy
// ============================================================================

struct CopyContext {
    void* dest;
    const void* src;
    size_t element_size;
};

namespace {

void copy_chunk(size_t start, size_t end, void* ctx) {
    CopyContext const* cc = static_cast<CopyContext*>(ctx);
    char* d = (char*)cc->dest + (start * cc->element_size);
    const char* s = (const char*)cc->src + (start * cc->element_size);
    memcpy(d, s, (end - start) * cc->element_size);
}

} // namespace

bool parallel_copy_impl(VjParallelContext* ctx, void* dest, const void* src,
                       size_t count, size_t element_size) {
    if (!ctx || !dest || !src) return false;
    
    CopyContext cc = {
        .dest = dest,
        .src = src,
        .element_size = element_size
    };
    
    parallel_execute_chunks(ctx, count, copy_chunk, &cc);
    return true;
}

VjParallelArray* parallel_clone_impl(VjParallelContext* ctx,
                                    const VjParallelArray* arr) {
    if (!ctx || !arr) return nullptr;
    
    VjParallelArray* clone = parray_alloc_impl(arr->count, arr->element_size);
    if (!clone) return nullptr;
    
    parallel_copy_impl(ctx, clone->data, arr->data, arr->count, arr->element_size);
    return clone;
}

// ============================================================================
// Scan Operations - Blelloch Parallel Scan
// ============================================================================

// Context for upsweep/downsweep workers
struct BlellochSweepCtx {
    char* work;
    size_t elem_size;
    size_t stride;
    size_t half_stride;
    size_t start_op;
    size_t end_op;
    size_t n;
    VjScanFn* func;
    void* user_data;
};

namespace {

void* blelloch_upsweep_worker(void* arg) {
    BlellochSweepCtx const* uc = static_cast<BlellochSweepCtx*>(arg);
    char temp[256];
    void* temp_ptr = uc->elem_size <= sizeof(temp) ? temp : vj_heap_alloc(uc->elem_size);
    
    for (size_t k = uc->start_op; k < uc->end_op; k++) {
        size_t const right = (k * uc->stride) + uc->stride - 1;
        size_t const left = (k * uc->stride) + uc->half_stride - 1;

        if (right < uc->n && left < uc->n) {
            uc->func(uc->work + (left * uc->elem_size), uc->work + (right * uc->elem_size),
                     temp_ptr, uc->user_data);
            memcpy(uc->work + (right * uc->elem_size), temp_ptr, uc->elem_size);
        }
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
    return nullptr;
}

void* blelloch_downsweep_worker(void* arg) {
    BlellochSweepCtx const* dc = static_cast<BlellochSweepCtx*>(arg);
    char temp[256];
    char swap[256];
    void* temp_ptr = dc->elem_size <= sizeof(temp) ? temp : vj_heap_alloc(dc->elem_size);
    void* swap_ptr = dc->elem_size <= sizeof(swap) ? swap : vj_heap_alloc(dc->elem_size);
    
    for (size_t k = dc->start_op; k < dc->end_op; k++) {
        size_t const right = (k * dc->stride) + dc->stride - 1;
        size_t const left = (k * dc->stride) + dc->half_stride - 1;

        if (right < dc->n && left < dc->n) {
            // temp = work[left]
            memcpy(swap_ptr, dc->work + (left * dc->elem_size), dc->elem_size);
            // work[left] = work[right]
            memcpy(dc->work + (left * dc->elem_size), dc->work + (right * dc->elem_size),
                   dc->elem_size);
            // work[right] = func(temp, work[right])
            dc->func(swap_ptr, dc->work + (right * dc->elem_size), temp_ptr, dc->user_data);
            memcpy(dc->work + (right * dc->elem_size), temp_ptr, dc->elem_size);
        }
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
    if (swap_ptr != swap) vj_heap_free(swap_ptr);
    return nullptr;
}

bool scan_sequential(const VjParallelArray* input, VjParallelArray* output,
                     const void* initial, VjScanFn* func, void* user_data) {
    size_t const elem_size = input->element_size;
    char temp[256];
    void* temp_ptr = elem_size <= sizeof(temp) ? temp : vj_heap_alloc(elem_size);
    if (!temp_ptr) return false;

    memcpy(parray_get_impl(output, 0), initial, elem_size);
    for (size_t i = 1; i < input->count; ++i) {
        func(parray_get_impl(output, i - 1), parray_get_impl(input, i - 1), temp_ptr, user_data);
        memcpy(parray_get_impl(output, i), temp_ptr, elem_size);
    }

    if (temp_ptr != temp) vj_heap_free(temp_ptr);
    return true;
}

void run_blelloch_phase(char* work, size_t n, size_t elem_size, size_t num_threads,
                        size_t log_n, VjScanFn* func, void* user_data, bool downsweep) {
    void* (*const worker)(void*) =
        downsweep ? blelloch_downsweep_worker : blelloch_upsweep_worker;

    for (size_t level = 0; level < log_n; ++level) {
        size_t const d = downsweep ? log_n - 1 - level : level;
        size_t const stride = 1ULL << (d + 1);
        size_t const half_stride = 1ULL << d;
        size_t const num_ops = n / stride;
        if (num_ops == 0) continue;

        size_t const ops_per_thread = (num_ops + num_threads - 1) / num_threads;
        size_t const actual_threads = min_size(num_threads, num_ops);
        pthread_t* threads = static_cast<pthread_t*>(
            vj_heap_alloc(actual_threads * sizeof(pthread_t)));
        BlellochSweepCtx* contexts = static_cast<BlellochSweepCtx*>(
            vj_heap_alloc(actual_threads * sizeof(BlellochSweepCtx)));
        if (!threads || !contexts) {
            vj_heap_free(reinterpret_cast<void*>(threads));
            vj_heap_free(contexts);
            continue;
        }

        for (size_t thread = 0; thread < actual_threads; ++thread) {
            contexts[thread].work = work;
            contexts[thread].elem_size = elem_size;
            contexts[thread].stride = stride;
            contexts[thread].half_stride = half_stride;
            contexts[thread].start_op = thread * ops_per_thread;
            contexts[thread].end_op = min_size((thread + 1) * ops_per_thread, num_ops);
            contexts[thread].n = n;
            contexts[thread].func = func;
            contexts[thread].user_data = user_data;
            if (thread < actual_threads - 1) {
                pthread_create(&threads[thread], nullptr, worker, &contexts[thread]);
            }
        }

        worker(&contexts[actual_threads - 1]);
        for (size_t thread = 0; thread < actual_threads - 1; ++thread) {
            pthread_join(threads[thread], nullptr);
        }
        vj_heap_free(reinterpret_cast<void*>(threads));
        vj_heap_free(contexts);
    }
}

} // namespace

bool parallel_scan_exclusive_impl(VjParallelContext* ctx,
                                 const VjParallelArray* input,
                                 VjParallelArray* output,
                                 const void* initial,
                                 VjScanFn* func,
                                 void* user_data) {
    if (!ctx || !input || !output || !func) return false;
    if (input->count != output->count) return false;
    if (input->count == 0) return true;

    size_t const n = input->count;
    size_t const elem_size = input->element_size;
    size_t num_threads = ctx->config.num_threads;
    if (num_threads == 0) num_threads = get_cpu_count();

    if (n < ctx->config.min_chunk_size * 2) {
        return scan_sequential(input, output, initial, func, user_data);
    }

    char* work = static_cast<char*>(vj_heap_alloc(n * elem_size));
    if (!work) return false;
    memcpy(work, input->data, n * elem_size);

    size_t log_n = 0;
    for (size_t t = n; t > 1; t >>= 1) log_n++;

    run_blelloch_phase(work, n, elem_size, num_threads, log_n, func, user_data, false);
    memcpy(work + ((n - 1) * elem_size), initial, elem_size);
    run_blelloch_phase(work, n, elem_size, num_threads, log_n, func, user_data, true);
    memcpy(output->data, work, n * elem_size);
    vj_heap_free(work);
    return true;
}

bool parallel_scan_inclusive_impl(VjParallelContext* ctx,
                                 const VjParallelArray* input,
                                 VjParallelArray* output,
                                 VjScanFn* func,
                                 void* user_data) {
    if (!ctx || !input || !output || !func) return false;
    if (input->count != output->count) return false;
    if (input->count == 0) return true;
    
    // Sequential for now
    memcpy(parray_get_impl(output, 0), parray_get_impl(input, 0), input->element_size);
    
    char temp[256];
    void* temp_ptr = input->element_size <= sizeof(temp) 
                     ? temp 
                     : vj_heap_alloc(input->element_size);
    
    for (size_t i = 1; i < input->count; i++) {
        func(parray_get_impl(output, i - 1),
             parray_get_impl(input, i),
             temp_ptr, user_data);
        memcpy(parray_get_impl(output, i), temp_ptr, input->element_size);
    }
    
    if (temp_ptr != temp) vj_heap_free(temp_ptr);
    return true;
}

// ============================================================================
// Statistics
// ============================================================================

VjParallelStats parallel_stats_impl(const VjParallelContext* ctx) {
    (void)ctx;
    VjParallelStats stats{};
    stats.total_operations = 0;
    stats.total_elements_processed = 0;
    stats.total_time_ns = 0;
    stats.max_parallelism = 0;
    stats.speedup_factor = 1.0;
    return stats;
}

void parallel_reset_stats_impl(VjParallelContext* ctx) {
    (void)ctx;
}

} // namespace vj::runtime
