#pragma once
#include "vj/parallel.hpp"

namespace vj::runtime {

VjParallelConfig parallel_default_config_impl(void);
VjParallelContext* parallel_create_impl(VjParallelConfig config);
void parallel_destroy_impl(VjParallelContext* ctx);
VjParallelContext* parallel_global_impl(void);
VjParallelArray* parray_create_impl(const void* data, size_t count, size_t element_size);
VjParallelArray* parray_wrap_impl(void* data, size_t count, size_t element_size);
VjParallelArray* parray_alloc_impl(size_t count, size_t element_size);
void parray_destroy_impl(VjParallelArray* arr);
void* parray_get_impl(const VjParallelArray* arr, size_t index);
void* parray_data_impl(const VjParallelArray* arr);
size_t parray_count_impl(const VjParallelArray* arr);
bool parallel_map_impl(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, VjMapFn* func, void* user_data);
bool parallel_map_inplace_impl(VjParallelContext* ctx, VjParallelArray* arr, VjMapFn* func, void* user_data);
VjParallelArray* parallel_filter_impl(VjParallelContext* ctx, const VjParallelArray* input, VjFilterFn* predicate, void* user_data);
size_t parallel_count_if_impl(VjParallelContext* ctx, const VjParallelArray* input, VjFilterFn* predicate, void* user_data);
bool parallel_reduce_impl(VjParallelContext* ctx, const VjParallelArray* input, const void* initial, void* result, VjReduceFn* func, void* user_data);
bool parallel_scan_exclusive_impl(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, const void* initial, VjScanFn* func, void* user_data);
bool parallel_scan_inclusive_impl(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, VjScanFn* func, void* user_data);
bool parallel_foreach_impl(VjParallelContext* ctx, VjParallelArray* arr, VjForEachFn* func, void* user_data);
bool parallel_for_impl(VjParallelContext* ctx, size_t start, size_t end, void (*func)(size_t index, void* user_data), void* user_data);
bool parallel_sort_impl(VjParallelContext* ctx, VjParallelArray* arr, VjCompareFn* compare, void* user_data);
bool parallel_stable_sort_impl(VjParallelContext* ctx, VjParallelArray* arr, VjCompareFn* compare, void* user_data);
bool parallel_is_sorted_impl(VjParallelContext* ctx, const VjParallelArray* arr, VjCompareFn* compare, void* user_data);
size_t parallel_find_if_impl(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data);
bool parallel_any_of_impl(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data);
bool parallel_all_of_impl(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data);
bool parallel_none_of_impl(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data);
bool parallel_generate_impl(VjParallelContext* ctx, VjParallelArray* arr, VjGenerateFn* generator, void* user_data);
bool parallel_fill_impl(VjParallelContext* ctx, VjParallelArray* arr, const void* value);
bool parallel_iota_impl(VjParallelContext* ctx, VjParallelArray* arr, int64_t start);
VjParallelRange range_impl(size_t start, size_t end);
VjParallelRange range_step_impl(size_t start, size_t end, size_t step);
size_t range_split_impl(VjParallelRange range, size_t num_chunks, VjParallelRange* chunks);
int64_t parallel_sum_i64_impl(VjParallelContext* ctx, const int64_t* data, size_t count);
double parallel_sum_f64_impl(VjParallelContext* ctx, const double* data, size_t count);
int64_t parallel_min_i64_impl(VjParallelContext* ctx, const int64_t* data, size_t count);
int64_t parallel_max_i64_impl(VjParallelContext* ctx, const int64_t* data, size_t count);
double parallel_dot_product_impl(VjParallelContext* ctx, const double* a, const double* b, size_t count);
VjPipeline* pipeline_create_impl(void);
bool pipeline_add_map_impl(VjPipeline* pipeline, VjMapFn* func, size_t output_size, void* user_data);
bool pipeline_add_filter_impl(VjPipeline* pipeline, VjFilterFn* func, void* user_data);
bool pipeline_add_foreach_impl(VjPipeline* pipeline, VjForEachFn* func, void* user_data);
VjParallelArray* pipeline_execute_impl(VjPipeline* pipeline, VjParallelContext* ctx, const VjParallelArray* input);
void pipeline_destroy_impl(VjPipeline* pipeline);
bool parallel_copy_impl(VjParallelContext* ctx, void* dest, const void* src, size_t count, size_t element_size);
VjParallelArray* parallel_clone_impl(VjParallelContext* ctx, const VjParallelArray* arr);
VjParallelStats parallel_stats_impl(const VjParallelContext* ctx);
void parallel_reset_stats_impl(VjParallelContext* ctx);

}  // namespace vj::runtime
