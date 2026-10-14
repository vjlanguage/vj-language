/**
 * @file mem_bench.cpp
 * @brief Memory Optimization Benchmarks for VJ Language
 * 
 * Benchmarks for lazy initialization, cache optimization, and other
 * memory features.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cstdint>
#include <cstdbool>
#include <stdatomic.h>
#include <cstdalign>

// Include memory optimization headers
extern "C" {
#include "vj/lazy_init.hpp"
#include "vj/cache_opt.hpp"
}


// ============================================================================
// Timing Utilities
// ============================================================================

typedef struct {
    struct timespec start;
    struct timespec end;
} Timer;

static void timer_start(Timer* t) {
    clock_gettime(CLOCK_MONOTONIC, &t->start);
}

static void timer_stop(Timer* t) {
    clock_gettime(CLOCK_MONOTONIC, &t->end);
}

static double timer_elapsed_ms(const Timer* t) {
    double start_ms = t->start.tv_sec * 1000.0 + t->start.tv_nsec / 1000000.0;
    double end_ms = t->end.tv_sec * 1000.0 + t->end.tv_nsec / 1000000.0;
    return end_ms - start_ms;
}

static void print_result(const char* name, double elapsed_ms, size_t iterations) {
    double ops_per_sec = (iterations / elapsed_ms) * 1000.0;
    printf("  %-45s %8.2f ms  (%12.0f ops/sec)\n", name, elapsed_ms, ops_per_sec);
}

static void print_result_bytes(const char* name, double elapsed_ms, size_t bytes) {
    double mb_per_sec = (bytes / (1024.0 * 1024.0)) / (elapsed_ms / 1000.0);
    printf("  %-45s %8.2f ms  (%8.2f MB/sec)\n", name, elapsed_ms, mb_per_sec);
}

static void print_header(const char* section) {
    printf("\n=== %s ===\n", section);
}

// ============================================================================
// Memory Pool Benchmarks (using simple free list as pool simulation)
// ============================================================================

typedef struct PoolBlock {
    struct PoolBlock* next;
} PoolBlock;

typedef struct SimplePool {
    PoolBlock* free_list;
    void* arena;
    size_t block_size;
    size_t capacity;
} SimplePool;

static SimplePool* simple_pool_create(size_t block_size, size_t capacity) {
    SimplePool* pool = static_cast<SimplePool*>(malloc(sizeof(SimplePool)));
    if (!pool) return nullptr;
    
    pool->block_size = block_size < sizeof(PoolBlock) ? sizeof(PoolBlock) : block_size;
    pool->capacity = capacity;
    pool->arena = static_cast<decltype(pool->arena)>(malloc(pool->block_size * capacity));
    if (!pool->arena) {
        free(pool);
        return nullptr;
    }
    
    pool->free_list = nullptr;
    for (size_t i = 0; i < capacity; i++) {
        PoolBlock* block = (PoolBlock*)((char*)pool->arena + i * pool->block_size);
        block->next = pool->free_list;
        pool->free_list = block;
    }
    
    return pool;
}

static void* simple_pool_alloc(SimplePool* pool) {
    if (!pool->free_list) return nullptr;
    PoolBlock* block = pool->free_list;
    pool->free_list = block->next;
    return block;
}

static void simple_pool_free(SimplePool* pool, void* ptr) {
    PoolBlock* block = (PoolBlock*)ptr;
    block->next = pool->free_list;
    pool->free_list = block;
}

static void simple_pool_destroy(SimplePool* pool) {
    if (pool) {
        free(pool->arena);
        free(pool);
    }
}

static void bench_mem_pool(void) {
    print_header("Memory Pool Benchmarks");
    
    Timer t;
    const size_t iterations = 100000;
    
    SimplePool* pool = simple_pool_create(64, 1024);
    if (!pool) {
        printf("  [SKIP] Memory pool creation failed\n");
        return;
    }
    
    void* ptrs[1000];
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        ptrs[i % 1000] = simple_pool_alloc(pool);
        if ((i + 1) % 1000 == 0) {
            for (size_t j = 0; j < 500; j++) {
                simple_pool_free(pool, ptrs[j]);
            }
        }
    }
    timer_stop(&t);
    print_result("Pool alloc/free cycle", timer_elapsed_ms(&t), iterations);
    
    simple_pool_destroy(pool);
    
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        ptrs[i % 1000] = malloc(64);
        if ((i + 1) % 1000 == 0) {
            for (size_t j = 0; j < 500; j++) {
                free(ptrs[j]);
            }
        }
    }
    timer_stop(&t);
    print_result("Raw malloc/free cycle (baseline)", timer_elapsed_ms(&t), iterations);
    
    for (size_t i = 500; i < 1000; i++) {
        free(ptrs[i]);
    }
}

// ============================================================================
// Lazy Initialization Benchmarks  
// ============================================================================

static void* simple_alloc(void* ctx) {
    (void)ctx;
    return malloc(256);
}

static void bench_lazy_init(void) {
    print_header("Lazy Initialization Benchmarks");
    
    Timer t;
    const size_t iterations = 100000;
    
    // Benchmark VjOnceCell - first access
    VjOnceCell cells[1000];
    for (size_t i = 0; i < 1000; i++) {
        cells[i] = VJ_ONCE_CELL_INIT;
    }
    
    void* results[1000];
    timer_start(&t);
    for (size_t i = 0; i < 1000; i++) {
        results[i] = vj_once_get(&cells[i], simple_alloc, nullptr);
    }
    timer_stop(&t);
    print_result("OnceCell first access (1000 cells)", timer_elapsed_ms(&t), 1000);
    
    // Benchmark VjOnceCell - cached access
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        void* v = static_cast<void*>(vj_once_get(&cells[i % 1000], simple_alloc, nullptr));
        (void)v;
    }
    timer_stop(&t);
    print_result("OnceCell cached access", timer_elapsed_ms(&t), iterations);
    
    for (size_t i = 0; i < 1000; i++) {
        free(results[i]);
    }
    
    // Benchmark VjLazyPtr
    VjLazyPtr lazy_ptrs[1000];
    for (size_t i = 0; i < 1000; i++) {
        lazy_ptrs[i] = VJ_LAZY_PTR_INIT(256);
    }
    
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        void* v = static_cast<void*>(vj_lazy_ptr_get(&lazy_ptrs[i % 1000]));
        (void)v;
    }
    timer_stop(&t);
    print_result("LazyPtr access (mixed init/cached)", timer_elapsed_ms(&t), iterations);
    
    for (size_t i = 0; i < 1000; i++) {
        vj_lazy_ptr_free(&lazy_ptrs[i]);
    }
    
    // Benchmark VjDeferredQueue
    VjDeferredQueue* queue = vj_deferred_create();
    
    timer_start(&t);
    for (size_t i = 0; i < 10000; i++) {
        vj_deferred_add(queue, simple_alloc, nullptr);
    }
    timer_stop(&t);
    print_result("DeferredQueue add (10000 tasks)", timer_elapsed_ms(&t), 10000);
    
    vj_deferred_process(queue);
    printf("  Deferred tasks processed\n");
    
    vj_deferred_destroy(queue);
}

// ============================================================================
// Cache Optimization Benchmarks
// ============================================================================

static void bench_cache_opt(void) {
    print_header("Cache Optimization Benchmarks");
    
    Timer t;
    const size_t iterations = 100000;
    
    // Cache-aligned allocation
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        void* ptr = vj_cache_alloc(64);
        vj_cache_free(ptr);
    }
    timer_stop(&t);
    print_result("Cache-aligned alloc/free (64 bytes)", timer_elapsed_ms(&t), iterations);
    
    // Compare with regular allocation
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        void* ptr = static_cast<void*>(malloc(64));
        free(ptr);
    }
    timer_stop(&t);
    print_result("Regular alloc/free (baseline)", timer_elapsed_ms(&t), iterations);
    
    // Cache array access patterns
    VjCacheArray arr;
    if (vj_cache_array_init(&arr, sizeof(int), 10000)) {
        int* data = (int*)arr.data;
        
        // Sequential access
        timer_start(&t);
        long sum = 0;
        for (size_t j = 0; j < 100; j++) {
            for (size_t i = 0; i < arr.capacity; i++) {
                data[i] = (int)i;
                sum += data[i];
            }
        }
        timer_stop(&t);
        print_result("Cache array sequential access", timer_elapsed_ms(&t), arr.capacity * 100);
        (void)sum;
        
        // Strided access (cache unfriendly)
        timer_start(&t);
        sum = 0;
        for (size_t j = 0; j < 100; j++) {
            for (size_t i = 0; i < arr.capacity; i += 16) {
                sum += data[i];
            }
        }
        timer_stop(&t);
        print_result("Cache array strided access (16)", timer_elapsed_ms(&t), (arr.capacity / 16) * 100);
        
        vj_cache_array_destroy(&arr);
    }
}

// ============================================================================
// Combined Memory Workflow Benchmark
// ============================================================================

static void bench_combined_workflow(void) {
    print_header("Combined Memory Workflow");
    
    Timer t;
    
    VjOnceCell cells[100];
    for (size_t i = 0; i < 100; i++) {
        cells[i] = VJ_ONCE_CELL_INIT;
    }
    
    // Lazy symbol table initialization
    timer_start(&t);
    for (size_t i = 0; i < 10000; i++) {
        void* table = static_cast<void*>(vj_once_get(&cells[i % 100], simple_alloc, nullptr));
        (void)table;
    }
    timer_stop(&t);
    print_result("Lazy symbol table access (10K)", timer_elapsed_ms(&t), 10000);
    
    for (size_t i = 0; i < 100; i++) {
        if (vj_once_is_ready(&cells[i])) {
            free(cells[i].value);
        }
    }
}

// ============================================================================
// Memory Throughput Benchmark
// ============================================================================

static void bench_memory_throughput(void) {
    print_header("Memory Throughput");
    
    Timer t;
    const size_t buffer_size = 16 * 1024 * 1024;  // 16 MB
    const size_t iterations = 10;
    
    uint8_t* src = static_cast<uint8_t*>(malloc(buffer_size));
    uint8_t* dst = static_cast<uint8_t*>(malloc(buffer_size));
    
    if (!src || !dst) {
        printf("  [SKIP] Could not allocate test buffers\n");
        free(src);
        free(dst);
        return;
    }
    
    memset(src, 0xAA, buffer_size);
    
    // memcpy benchmark
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        memcpy(dst, src, buffer_size);
    }
    timer_stop(&t);
    print_result_bytes("memcpy throughput (16MB x 10)", timer_elapsed_ms(&t), buffer_size * iterations);
    
    // memset benchmark
    timer_start(&t);
    for (size_t i = 0; i < iterations; i++) {
        memset(dst, (int)(i & 0xFF), buffer_size);
    }
    timer_stop(&t);
    print_result_bytes("memset throughput (16MB x 10)", timer_elapsed_ms(&t), buffer_size * iterations);
    
    // Cache-aligned copy
    uint8_t* aligned_src = static_cast<uint8_t*>(vj_cache_alloc(buffer_size));
    uint8_t* aligned_dst = static_cast<uint8_t*>(vj_cache_alloc(buffer_size));
    
    if (aligned_src && aligned_dst) {
        memset(aligned_src, 0xBB, buffer_size);
        
        timer_start(&t);
        for (size_t i = 0; i < iterations; i++) {
            memcpy(aligned_dst, aligned_src, buffer_size);
        }
        timer_stop(&t);
        print_result_bytes("Cache-aligned copy (16MB x 10)", timer_elapsed_ms(&t), buffer_size * iterations);
        
        vj_cache_free(aligned_src);
        vj_cache_free(aligned_dst);
    }
    
    free(src);
    free(dst);
}

// ============================================================================
// Stress Test: Allocation Patterns
// ============================================================================

static void bench_allocation_patterns(void) {
    print_header("Allocation Patterns");
    
    Timer t;
    void* ptrs[1000];
    
    // Small allocations
    timer_start(&t);
    for (size_t i = 0; i < 100000; i++) {
        ptrs[i % 1000] = malloc(16);
        if ((i + 1) % 1000 == 0) {
            for (size_t j = 0; j < 1000; j++) {
                free(ptrs[j]);
            }
        }
    }
    timer_stop(&t);
    print_result("Small allocs (16 bytes)", timer_elapsed_ms(&t), 100000);
    
    // Medium allocations
    timer_start(&t);
    for (size_t i = 0; i < 100000; i++) {
        ptrs[i % 1000] = malloc(256);
        if ((i + 1) % 1000 == 0) {
            for (size_t j = 0; j < 1000; j++) {
                free(ptrs[j]);
            }
        }
    }
    timer_stop(&t);
    print_result("Medium allocs (256 bytes)", timer_elapsed_ms(&t), 100000);
    
    // Large allocations
    timer_start(&t);
    for (size_t i = 0; i < 10000; i++) {
        ptrs[i % 100] = malloc(4096);
        if ((i + 1) % 100 == 0) {
            for (size_t j = 0; j < 100; j++) {
                free(ptrs[j]);
            }
        }
    }
    timer_stop(&t);
    print_result("Large allocs (4KB)", timer_elapsed_ms(&t), 10000);
}

// ============================================================================
// Summary Report
// ============================================================================

static void print_summary(void) {
    printf("\n");
    printf("============================================================\n");
    printf("Memory Benchmark Summary\n");
    printf("============================================================\n");
    printf("\nKey Findings:\n");
    printf("- Memory pools reduce allocation overhead for fixed-size objects\n");
    printf("- Lazy initialization amortizes expensive setup costs\n");
    printf("- Cache-aligned allocations improve memory access patterns\n");
    printf("\nRecommendations:\n");
    printf("- Use memory pools for frequently allocated/freed objects\n");
    printf("- Use lazy init for rarely-accessed expensive resources\n");
    printf("- Align hot data structures to cache line boundaries\n");
    printf("\n");
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char* argv[]) {
    bool verbose = false;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-v|--verbose] [-h|--help]\n", argv[0]);
            printf("\nOptions:\n");
            printf("  -v, --verbose   Show detailed output\n");
            printf("  -h, --help      Show this help\n");
            return 0;
        }
    }
    
    printf("============================================================\n");
    printf("VJ Language Memory Optimization Benchmarks\n");
    printf("============================================================\n");
    
    if (verbose) {
        printf("Running in verbose mode\n");
    }
    
    bench_mem_pool();
    bench_lazy_init();
    bench_cache_opt();
    bench_combined_workflow();
    bench_memory_throughput();
    bench_allocation_patterns();
    
    print_summary();
    
    return 0;
}
