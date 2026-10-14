/**
 * @file bench_concurrency.cpp
 * @brief Benchmarks for concurrency primitives and parallel operations
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdbool>
#include <ctime>
#include <pthread.h>

extern "C" {
#include "vj/atomics.hpp"
#include "vj/lockfree.hpp"
#include "vj/parallel.hpp"
}


// ============================================================================
// Timing Utilities
// ============================================================================

static uint64_t get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static double ns_to_ms(uint64_t ns) {
    return (double)ns / 1000000.0;
}

static double ns_to_ops_per_sec(uint64_t ns, size_t ops) {
    return (double)ops / ((double)ns / 1000000000.0);
}

#define BENCH_START() uint64_t __start = get_time_ns()
#define BENCH_END() (get_time_ns() - __start)

// ============================================================================
// Atomic Operations Benchmarks
// ============================================================================

#define ATOMIC_ITERS 10000000

static void bench_atomic_increment(void) {
    printf("Atomic increment (single thread):\n");
    
    VjAtomicInt64 counter;
    vj_atomic_int64_init(&counter, 0);
    
    BENCH_START();
    for (int i = 0; i < ATOMIC_ITERS; i++) {
        vj_atomic_int64_fetch_add(&counter, 1, VJ_MO_SEQ_CST);
    }
    uint64_t elapsed = BENCH_END();
    
    printf("  %d ops in %.2f ms (%.2f M ops/sec)\n",
           ATOMIC_ITERS, ns_to_ms(elapsed),
           ns_to_ops_per_sec(elapsed, ATOMIC_ITERS) / 1000000.0);
}

typedef struct {
    VjAtomicInt64* counter;
    int iters;
} AtomicThreadArg;

static void* atomic_thread_func(void* arg) {
    AtomicThreadArg* a = static_cast<AtomicThreadArg*>(arg);
    for (int i = 0; i < a->iters; i++) {
        vj_atomic_int64_fetch_add(a->counter, 1, VJ_MO_SEQ_CST);
    }
    return nullptr;
}

static void bench_atomic_contention(int num_threads) {
    printf("Atomic increment (%d threads contending):\n", num_threads);
    
    VjAtomicInt64 counter;
    vj_atomic_int64_init(&counter, 0);
    
    int iters_per_thread = ATOMIC_ITERS / num_threads;
    pthread_t* threads = static_cast<pthread_t*>(malloc(num_threads * sizeof(pthread_t)));
    AtomicThreadArg* args = static_cast<AtomicThreadArg*>(malloc(num_threads * sizeof(AtomicThreadArg)));
    
    for (int i = 0; i < num_threads; i++) {
        args[i].counter = &counter;
        args[i].iters = iters_per_thread;
    }
    
    BENCH_START();
    for (int i = 0; i < num_threads; i++) {
        pthread_create(&threads[i], nullptr, atomic_thread_func, &args[i]);
    }
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], nullptr);
    }
    uint64_t elapsed = BENCH_END();
    
    printf("  %d ops in %.2f ms (%.2f M ops/sec)\n",
           iters_per_thread * num_threads, ns_to_ms(elapsed),
           ns_to_ops_per_sec(elapsed, iters_per_thread * num_threads) / 1000000.0);
    
    free(threads);
    free(args);
}

// ============================================================================
// Spinlock Benchmarks
// ============================================================================

#define SPINLOCK_ITERS 1000000

typedef struct {
    VjSpinlock* lock;
    int64_t* counter;
    int iters;
} SpinlockThreadArg;

static void* spinlock_thread_func(void* arg) {
    SpinlockThreadArg* a = static_cast<SpinlockThreadArg*>(arg);
    for (int i = 0; i < a->iters; i++) {
        vj_spinlock_lock(a->lock);
        (*a->counter)++;
        vj_spinlock_unlock(a->lock);
    }
    return nullptr;
}

static void bench_spinlock(int num_threads) {
    printf("Spinlock (%d threads):\n", num_threads);
    
    VjSpinlock lock;
    vj_spinlock_init(&lock);
    int64_t counter = 0;
    
    int iters_per_thread = SPINLOCK_ITERS / num_threads;
    pthread_t* threads = static_cast<pthread_t*>(malloc(num_threads * sizeof(pthread_t)));
    SpinlockThreadArg* args = static_cast<SpinlockThreadArg*>(malloc(num_threads * sizeof(SpinlockThreadArg)));
    
    for (int i = 0; i < num_threads; i++) {
        args[i].lock = &lock;
        args[i].counter = &counter;
        args[i].iters = iters_per_thread;
    }
    
    BENCH_START();
    for (int i = 0; i < num_threads; i++) {
        pthread_create(&threads[i], nullptr, spinlock_thread_func, &args[i]);
    }
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], nullptr);
    }
    uint64_t elapsed = BENCH_END();
    
    printf("  %d lock/unlock pairs in %.2f ms (%.2f M ops/sec)\n",
           iters_per_thread * num_threads, ns_to_ms(elapsed),
           ns_to_ops_per_sec(elapsed, iters_per_thread * num_threads) / 1000000.0);
    
    free(threads);
    free(args);
}

// ============================================================================
// MPMC Queue Benchmarks
// ============================================================================

#define QUEUE_ITERS 1000000

typedef struct {
    VjMPMCQueue* queue;
    int items;
    bool producer;
} QueueThreadArg;

static void* queue_producer(void* arg) {
    QueueThreadArg* a = static_cast<QueueThreadArg*>(arg);
    for (int i = 0; i < a->items; i++) {
        while (!vj_mpmc_queue_enqueue(a->queue, (uint64_t)(i + 1))) {
            // Spin
        }
    }
    return nullptr;
}

static void* queue_consumer(void* arg) {
    QueueThreadArg* a = static_cast<QueueThreadArg*>(arg);
    uint64_t value;
    for (int i = 0; i < a->items; i++) {
        while (!vj_mpmc_queue_dequeue(a->queue, &value)) {
            // Spin
        }
    }
    return nullptr;
}

static void bench_mpmc_queue(int producers, int consumers) {
    printf("MPMC Queue (%d producers, %d consumers):\n", producers, consumers);
    
    VjMPMCQueue queue;
    vj_mpmc_queue_init(&queue, 4096);
    
    int items_per_producer = QUEUE_ITERS / producers;
    int items_per_consumer = QUEUE_ITERS / consumers;
    
    int total_threads = producers + consumers;
    pthread_t* threads = static_cast<pthread_t*>(malloc(total_threads * sizeof(pthread_t)));
    QueueThreadArg* args = static_cast<QueueThreadArg*>(malloc(total_threads * sizeof(QueueThreadArg)));
    
    for (int i = 0; i < producers; i++) {
        args[i].queue = &queue;
        args[i].items = items_per_producer;
        args[i].producer = true;
    }
    for (int i = 0; i < consumers; i++) {
        args[producers + i].queue = &queue;
        args[producers + i].items = items_per_consumer;
        args[producers + i].producer = false;
    }
    
    BENCH_START();
    for (int i = 0; i < producers; i++) {
        pthread_create(&threads[i], nullptr, queue_producer, &args[i]);
    }
    for (int i = 0; i < consumers; i++) {
        pthread_create(&threads[producers + i], nullptr, queue_consumer, &args[producers + i]);
    }
    for (int i = 0; i < total_threads; i++) {
        pthread_join(threads[i], nullptr);
    }
    uint64_t elapsed = BENCH_END();
    
    printf("  %d items in %.2f ms (%.2f M items/sec)\n",
           QUEUE_ITERS, ns_to_ms(elapsed),
           ns_to_ops_per_sec(elapsed, QUEUE_ITERS) / 1000000.0);
    
    vj_mpmc_queue_destroy(&queue);
    free(threads);
    free(args);
}

// ============================================================================
// Lock-Free Stack Benchmarks
// ============================================================================

#define STACK_ITERS 500000

static void bench_lf_stack_single(void) {
    printf("Lock-Free Stack (single thread, push then pop):\n");
    
    VjLFStack stack;
    vj_lf_stack_init(&stack);
    
    // Push all items
    BENCH_START();
    for (int i = 0; i < STACK_ITERS; i++) {
        vj_lf_stack_push(&stack, (uint64_t)(i + 1));
    }
    
    // Pop all items
    uint64_t value;
    for (int i = 0; i < STACK_ITERS; i++) {
        vj_lf_stack_pop(&stack, &value);
    }
    uint64_t elapsed = BENCH_END();
    
    printf("  %d push+pop ops in %.2f ms (%.2f M ops/sec)\n",
           STACK_ITERS * 2, ns_to_ms(elapsed),
           ns_to_ops_per_sec(elapsed, STACK_ITERS * 2) / 1000000.0);
    
    vj_lf_stack_destroy(&stack);
}

// ============================================================================
// Parallel Map Benchmarks
// ============================================================================

#define PARALLEL_SIZE 10000000

static void double_value_bench(void* input, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = *(int64_t*)input * 2;
}

static void bench_parallel_map(void) {
    printf("\n=== Parallel Map Benchmark ===\n");
    
    // Create input array
    VjParallelArray* input = vj_parray_alloc(PARALLEL_SIZE, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(PARALLEL_SIZE, sizeof(int64_t));
    
    int64_t* data = static_cast<int64_t*>(vj_parray_data(input));
    for (size_t i = 0; i < PARALLEL_SIZE; i++) {
        data[i] = (int64_t)i;
    }
    
    // Sequential baseline
    printf("\nSequential map:\n");
    {
        VjParallelConfig seq_config = vj_parallel_default_config();
        seq_config.num_threads = 1;
        VjParallelContext* ctx = vj_parallel_create(seq_config);
        
        BENCH_START();
        vj_parallel_map(ctx, input, output, double_value_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms (%.2f M elements/sec)\n",
               PARALLEL_SIZE, ns_to_ms(elapsed),
               ns_to_ops_per_sec(elapsed, PARALLEL_SIZE) / 1000000.0);
        
        vj_parallel_destroy(ctx);
    }
    
    // Parallel versions
    int thread_counts[] = {2, 4, 8};
    for (int t = 0; t < 3; t++) {
        int num_threads = thread_counts[t];
        
        printf("\nParallel map (%d threads):\n", num_threads);
        
        VjParallelConfig config = vj_parallel_default_config();
        config.num_threads = num_threads;
        VjParallelContext* ctx = vj_parallel_create(config);
        
        BENCH_START();
        vj_parallel_map(ctx, input, output, double_value_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms (%.2f M elements/sec)\n",
               PARALLEL_SIZE, ns_to_ms(elapsed),
               ns_to_ops_per_sec(elapsed, PARALLEL_SIZE) / 1000000.0);
        
        vj_parallel_destroy(ctx);
    }
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
}

// ============================================================================
// Parallel Reduce Benchmarks
// ============================================================================

static void sum_reduce_bench(const void* left, const void* right, void* result, void* user_data) {
    (void)user_data;
    *(int64_t*)result = *(const int64_t*)left + *(const int64_t*)right;
}

static void bench_parallel_reduce(void) {
    printf("\n=== Parallel Reduce Benchmark ===\n");
    
    VjParallelArray* arr = vj_parray_alloc(PARALLEL_SIZE, sizeof(int64_t));
    
    int64_t* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < PARALLEL_SIZE; i++) {
        data[i] = 1;  // Sum should equal PARALLEL_SIZE
    }
    
    // Sequential baseline
    printf("\nSequential reduce:\n");
    {
        VjParallelConfig seq_config = vj_parallel_default_config();
        seq_config.num_threads = 1;
        VjParallelContext* ctx = vj_parallel_create(seq_config);
        
        int64_t initial = 0;
        int64_t result;
        
        BENCH_START();
        vj_parallel_reduce(ctx, arr, &initial, &result, sum_reduce_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms (%.2f M elements/sec) [result=%lld]\n",
               PARALLEL_SIZE, ns_to_ms(elapsed),
               ns_to_ops_per_sec(elapsed, PARALLEL_SIZE) / 1000000.0,
               (long long)result);
        
        vj_parallel_destroy(ctx);
    }
    
    // Parallel versions
    int thread_counts[] = {2, 4, 8};
    for (int t = 0; t < 3; t++) {
        int num_threads = thread_counts[t];
        
        printf("\nParallel reduce (%d threads):\n", num_threads);
        
        VjParallelConfig config = vj_parallel_default_config();
        config.num_threads = num_threads;
        VjParallelContext* ctx = vj_parallel_create(config);
        
        int64_t initial = 0;
        int64_t result;
        
        BENCH_START();
        vj_parallel_reduce(ctx, arr, &initial, &result, sum_reduce_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms (%.2f M elements/sec) [result=%lld]\n",
               PARALLEL_SIZE, ns_to_ms(elapsed),
               ns_to_ops_per_sec(elapsed, PARALLEL_SIZE) / 1000000.0,
               (long long)result);
        
        vj_parallel_destroy(ctx);
    }
    
    vj_parray_destroy(arr);
}

// ============================================================================
// Parallel Sort Benchmarks
// ============================================================================

#define SORT_SIZE 1000000

static int compare_int64_bench(const void* a, const void* b, void* user_data) {
    (void)user_data;
    int64_t va = *(const int64_t*)a;
    int64_t vb = *(const int64_t*)b;
    return (va > vb) - (va < vb);
}

static void bench_parallel_sort(void) {
    printf("\n=== Parallel Sort Benchmark ===\n");
    
    // Generate random data
    int64_t* template_data = static_cast<int64_t*>(malloc(SORT_SIZE * sizeof(int64_t)));
    for (size_t i = 0; i < SORT_SIZE; i++) {
        template_data[i] = (int64_t)rand();
    }
    
    // Sequential baseline
    printf("\nSequential sort:\n");
    {
        VjParallelArray* arr = vj_parray_create(template_data, SORT_SIZE, sizeof(int64_t));
        
        VjParallelConfig seq_config = vj_parallel_default_config();
        seq_config.num_threads = 1;
        VjParallelContext* ctx = vj_parallel_create(seq_config);
        
        BENCH_START();
        vj_parallel_sort(ctx, arr, compare_int64_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms\n", SORT_SIZE, ns_to_ms(elapsed));
        
        vj_parray_destroy(arr);
        vj_parallel_destroy(ctx);
    }
    
    // Parallel versions
    int thread_counts[] = {2, 4, 8};
    for (int t = 0; t < 3; t++) {
        int num_threads = thread_counts[t];
        
        printf("\nParallel sort (%d threads):\n", num_threads);
        
        VjParallelArray* arr = vj_parray_create(template_data, SORT_SIZE, sizeof(int64_t));
        
        VjParallelConfig config = vj_parallel_default_config();
        config.num_threads = num_threads;
        VjParallelContext* ctx = vj_parallel_create(config);
        
        BENCH_START();
        vj_parallel_sort(ctx, arr, compare_int64_bench, nullptr);
        uint64_t elapsed = BENCH_END();
        
        printf("  %d elements in %.2f ms\n", SORT_SIZE, ns_to_ms(elapsed));
        
        vj_parray_destroy(arr);
        vj_parallel_destroy(ctx);
    }
    
    free(template_data);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("=== Concurrency & Parallelism Benchmarks ===\n\n");
    
    srand(42);  // Reproducible results
    
    // Atomic operations
    printf("=== Atomic Operations ===\n");
    bench_atomic_increment();
    bench_atomic_contention(2);
    bench_atomic_contention(4);
    bench_atomic_contention(8);
    
    // Spinlock
    printf("\n=== Spinlock ===\n");
    bench_spinlock(1);
    bench_spinlock(2);
    bench_spinlock(4);
    
    // MPMC Queue
    printf("\n=== MPMC Queue ===\n");
    bench_mpmc_queue(1, 1);
    bench_mpmc_queue(2, 2);
    bench_mpmc_queue(4, 4);
    
    // Lock-Free Stack (single-threaded to avoid race conditions)
    printf("\n=== Lock-Free Stack ===\n");
    bench_lf_stack_single();
    
    // Parallel operations
    bench_parallel_map();
    bench_parallel_reduce();
    bench_parallel_sort();
    
    printf("\n=== Benchmarks Complete ===\n");
    return 0;
}
