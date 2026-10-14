/**
 * @file parallel.h
 * @brief Parallel collections and algorithms for VJ Language
 * 
 * Provides parallel versions of common collection operations like
 * map, filter, reduce, and sort using the work-stealing scheduler.
 */

#ifndef VJ_PARALLEL_HPP
#define VJ_PARALLEL_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/atomics.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjParallelContext;
struct VjParallelArray;
struct VjParallelRange;
struct VjParallelTask;

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Configuration for parallel operations
 */
struct VjParallelConfig {
    size_t num_threads;           // Number of worker threads (0 = auto)
    size_t min_chunk_size;        // Minimum chunk size for splitting
    size_t max_chunk_size;        // Maximum chunk size
    bool work_stealing;           // Enable work stealing
    bool use_affinity;            // Use CPU affinity
};

/**
 * @brief Default parallel configuration
 */
VjParallelConfig vj_parallel_default_config(void);

// ============================================================================
// Parallel Context
// ============================================================================

/**
 * @brief Context for parallel operations
 */
struct VjParallelContext {
    VjParallelConfig config;
    VjAtomicBool shutdown;
    VjAtomicSize active_tasks;
    void* scheduler;              // Optional external scheduler
};

/**
 * @brief Create a parallel context
 */
VjParallelContext* vj_parallel_create(VjParallelConfig config);

/**
 * @brief Destroy a parallel context
 */
void vj_parallel_destroy(VjParallelContext* ctx);

/**
 * @brief Get/create global parallel context
 */
VjParallelContext* vj_parallel_global(void);

// ============================================================================
// Function Types
// ============================================================================

/**
 * @brief Map function: transforms one element
 */
using VjMapFn = void(void* input, void* output, void* user_data);

/**
 * @brief Filter predicate: returns true if element should be kept
 */
using VjFilterFn = bool(const void* element, void* user_data);

/**
 * @brief Reduce function: combines two elements into one
 */
using VjReduceFn = void(const void* left, const void* right,
                        void* result, void* user_data);

/**
 * @brief ForEach function: applied to each element
 */
using VjForEachFn = void(void* element, size_t index, void* user_data);

/**
 * @brief Compare function for sorting
 */
using VjCompareFn = int(const void* a, const void* b, void* user_data);

/**
 * @brief Generate function: generates element at index
 */
using VjGenerateFn = void(size_t index, void* output, void* user_data);

/**
 * @brief Scan function: like reduce but keeps intermediate results
 */
using VjScanFn = void(const void* left, const void* right,
                      void* result, void* user_data);

// ============================================================================
// Parallel Array Operations
// ============================================================================

/**
 * @brief Parallel array wrapper
 */
struct VjParallelArray {
    void* data;
    size_t count;
    size_t element_size;
    bool owned;                   // True if we own the memory
};

/**
 * @brief Create a parallel array (copies data)
 */
VjParallelArray* vj_parray_create(const void* data, size_t count, 
                                   size_t element_size);

/**
 * @brief Create a parallel array (wraps existing data, no copy)
 */
VjParallelArray* vj_parray_wrap(void* data, size_t count, size_t element_size);

/**
 * @brief Create an empty parallel array
 */
VjParallelArray* vj_parray_alloc(size_t count, size_t element_size);

/**
 * @brief Destroy a parallel array
 */
void vj_parray_destroy(VjParallelArray* arr);

/**
 * @brief Get element at index
 */
void* vj_parray_get(const VjParallelArray* arr, size_t index);

/**
 * @brief Get array data pointer
 */
void* vj_parray_data(const VjParallelArray* arr);

/**
 * @brief Get array count
 */
size_t vj_parray_count(const VjParallelArray* arr);

// ============================================================================
// Parallel Map
// ============================================================================

/**
 * @brief Parallel map operation
 * 
 * Applies function to each element in parallel, producing output array.
 * 
 * @param ctx Parallel context
 * @param input Input array
 * @param output Output array (must be pre-allocated)
 * @param func Map function
 * @param user_data User data passed to function
 * @return true on success
 */
bool vj_parallel_map(VjParallelContext* ctx,
                     const VjParallelArray* input,
                     VjParallelArray* output,
                     VjMapFn* func,
                     void* user_data);

/**
 * @brief In-place parallel map
 */
bool vj_parallel_map_inplace(VjParallelContext* ctx,
                              VjParallelArray* arr,
                              VjMapFn* func,
                              void* user_data);

// ============================================================================
// Parallel Filter
// ============================================================================

/**
 * @brief Parallel filter operation
 * 
 * Filters elements in parallel, returning new array.
 * 
 * @param ctx Parallel context
 * @param input Input array
 * @param predicate Filter predicate
 * @param user_data User data
 * @return New filtered array (caller owns)
 */
VjParallelArray* vj_parallel_filter(VjParallelContext* ctx,
                                     const VjParallelArray* input,
                                     VjFilterFn* predicate,
                                     void* user_data);

/**
 * @brief Count elements matching predicate
 */
size_t vj_parallel_count_if(VjParallelContext* ctx,
                            const VjParallelArray* input,
                            VjFilterFn* predicate,
                            void* user_data);

// ============================================================================
// Parallel Reduce
// ============================================================================

/**
 * @brief Parallel reduce operation
 * 
 * Reduces array to single value in parallel using associative operation.
 * 
 * @param ctx Parallel context
 * @param input Input array
 * @param initial Initial value (copied)
 * @param result Output result
 * @param func Reduce function (must be associative)
 * @param user_data User data
 * @return true on success
 */
bool vj_parallel_reduce(VjParallelContext* ctx,
                        const VjParallelArray* input,
                        const void* initial,
                        void* result,
                        VjReduceFn* func,
                        void* user_data);

// ============================================================================
// Parallel Scan (Prefix Sum)
// ============================================================================

/**
 * @brief Parallel exclusive scan (prefix sum)
 * 
 * Computes exclusive prefix sums in parallel.
 * output[i] = initial op input[0] op ... op input[i-1]
 * 
 * @param ctx Parallel context
 * @param input Input array
 * @param output Output array
 * @param initial Initial value
 * @param func Associative scan function
 * @param user_data User data
 * @return true on success
 */
bool vj_parallel_scan_exclusive(VjParallelContext* ctx,
                                 const VjParallelArray* input,
                                 VjParallelArray* output,
                                 const void* initial,
                                 VjScanFn* func,
                                 void* user_data);

/**
 * @brief Parallel inclusive scan
 * output[i] = input[0] op ... op input[i]
 */
bool vj_parallel_scan_inclusive(VjParallelContext* ctx,
                                 const VjParallelArray* input,
                                 VjParallelArray* output,
                                 VjScanFn* func,
                                 void* user_data);

// ============================================================================
// Parallel ForEach
// ============================================================================

/**
 * @brief Parallel for-each operation
 */
bool vj_parallel_foreach(VjParallelContext* ctx,
                          VjParallelArray* arr,
                          VjForEachFn* func,
                          void* user_data);

/**
 * @brief Parallel for loop over range
 */
bool vj_parallel_for(VjParallelContext* ctx,
                      size_t start, size_t end,
                      void (*func)(size_t index, void* user_data),
                      void* user_data);

// ============================================================================
// Parallel Sort
// ============================================================================

/**
 * @brief Parallel sort
 * 
 * Sorts array in parallel using parallel merge sort.
 */
bool vj_parallel_sort(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       VjCompareFn* compare,
                       void* user_data);

/**
 * @brief Parallel stable sort
 */
bool vj_parallel_stable_sort(VjParallelContext* ctx,
                              VjParallelArray* arr,
                              VjCompareFn* compare,
                              void* user_data);

/**
 * @brief Check if array is sorted
 */
bool vj_parallel_is_sorted(VjParallelContext* ctx,
                            const VjParallelArray* arr,
                            VjCompareFn* compare,
                            void* user_data);

// ============================================================================
// Parallel Search
// ============================================================================

/**
 * @brief Parallel find first matching element
 * @return Index of first match, or SIZE_MAX if not found
 */
size_t vj_parallel_find_if(VjParallelContext* ctx,
                            const VjParallelArray* arr,
                            VjFilterFn* predicate,
                            void* user_data);

/**
 * @brief Parallel any_of - check if any element matches
 */
bool vj_parallel_any_of(VjParallelContext* ctx,
                         const VjParallelArray* arr,
                         VjFilterFn* predicate,
                         void* user_data);

/**
 * @brief Parallel all_of - check if all elements match
 */
bool vj_parallel_all_of(VjParallelContext* ctx,
                         const VjParallelArray* arr,
                         VjFilterFn* predicate,
                         void* user_data);

/**
 * @brief Parallel none_of - check if no element matches
 */
bool vj_parallel_none_of(VjParallelContext* ctx,
                          const VjParallelArray* arr,
                          VjFilterFn* predicate,
                          void* user_data);

// ============================================================================
// Parallel Generate
// ============================================================================

/**
 * @brief Parallel generate - fill array with generated values
 */
bool vj_parallel_generate(VjParallelContext* ctx,
                           VjParallelArray* arr,
                           VjGenerateFn* generator,
                           void* user_data);

/**
 * @brief Parallel fill - fill array with single value
 */
bool vj_parallel_fill(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       const void* value);

/**
 * @brief Parallel iota - fill with incrementing values
 */
bool vj_parallel_iota(VjParallelContext* ctx,
                       VjParallelArray* arr,
                       int64_t start);

// ============================================================================
// Parallel Range Operations
// ============================================================================

/**
 * @brief Range descriptor for parallel iteration
 */
struct VjParallelRange {
    size_t start;
    size_t end;
    size_t step;
};

/**
 * @brief Create a range
 */
VjParallelRange vj_range(size_t start, size_t end);

/**
 * @brief Create a range with step
 */
VjParallelRange vj_range_step(size_t start, size_t end, size_t step);

/**
 * @brief Split range into chunks for parallel processing
 */
size_t vj_range_split(VjParallelRange range, size_t num_chunks,
                      VjParallelRange* chunks);

// ============================================================================
// Parallel Numeric Operations
// ============================================================================

/**
 * @brief Parallel sum of int64 array
 */
int64_t vj_parallel_sum_i64(VjParallelContext* ctx, const int64_t* data, 
                             size_t count);

/**
 * @brief Parallel sum of double array
 */
double vj_parallel_sum_f64(VjParallelContext* ctx, const double* data,
                            size_t count);

/**
 * @brief Parallel min of int64 array
 */
int64_t vj_parallel_min_i64(VjParallelContext* ctx, const int64_t* data,
                             size_t count);

/**
 * @brief Parallel max of int64 array
 */
int64_t vj_parallel_max_i64(VjParallelContext* ctx, const int64_t* data,
                             size_t count);

/**
 * @brief Parallel dot product
 */
double vj_parallel_dot_product(VjParallelContext* ctx,
                                const double* a, const double* b,
                                size_t count);

// ============================================================================
// Pipeline Operations
// ============================================================================

/**
 * @brief Pipeline stage type
 */
enum VjPipelineStageType {
    VJ_PIPELINE_MAP,
    VJ_PIPELINE_FILTER,
    VJ_PIPELINE_REDUCE,
    VJ_PIPELINE_FOREACH
};

/**
 * @brief Pipeline stage descriptor
 */
struct VjPipelineStage {
    VjPipelineStageType type;
    
    union {
        VjMapFn* map;
        VjFilterFn* filter;
        VjReduceFn* reduce;
        VjForEachFn* foreach;
    } func;
    
    void* user_data;
    size_t output_element_size;   // For map operations
};

/**
 * @brief Parallel pipeline
 */
struct VjPipeline {
    VjPipelineStage* stages;
    size_t stage_count;
    size_t capacity;
};

/**
 * @brief Create a pipeline
 */
VjPipeline* vj_pipeline_create(void);

/**
 * @brief Add map stage
 */
bool vj_pipeline_add_map(VjPipeline* pipeline, VjMapFn* func,
                          size_t output_size, void* user_data);

/**
 * @brief Add filter stage
 */
bool vj_pipeline_add_filter(VjPipeline* pipeline, VjFilterFn* func,
                             void* user_data);

/**
 * @brief Add foreach stage
 */
bool vj_pipeline_add_foreach(VjPipeline* pipeline, VjForEachFn* func,
                              void* user_data);

/**
 * @brief Execute pipeline
 */
VjParallelArray* vj_pipeline_execute(VjPipeline* pipeline,
                                      VjParallelContext* ctx,
                                      const VjParallelArray* input);

/**
 * @brief Destroy pipeline
 */
void vj_pipeline_destroy(VjPipeline* pipeline);

// ============================================================================
// Parallel Copy/Move
// ============================================================================

/**
 * @brief Parallel memory copy
 */
bool vj_parallel_copy(VjParallelContext* ctx, void* dest, const void* src,
                       size_t count, size_t element_size);

/**
 * @brief Parallel array copy
 */
VjParallelArray* vj_parallel_clone(VjParallelContext* ctx,
                                    const VjParallelArray* arr);

// ============================================================================
// Statistics
// ============================================================================

/**
 * @brief Parallel operation statistics
 */
struct VjParallelStats {
    uint64_t total_operations;
    uint64_t total_elements_processed;
    uint64_t total_time_ns;
    size_t max_parallelism;
    double speedup_factor;        // vs sequential
};

/**
 * @brief Get statistics for parallel context
 */
VjParallelStats vj_parallel_stats(const VjParallelContext* ctx);

/**
 * @brief Reset statistics
 */
void vj_parallel_reset_stats(VjParallelContext* ctx);


#endif /* VJ_PARALLEL_H */
