/** @file parallel_interop.cpp */
#include "vj/runtime/parallel_impl.hpp"
#include "vj/parallel.hpp"

VjParallelConfig vj_parallel_default_config(void) {
    return vj::runtime::parallel_default_config_impl();
}

VjParallelContext* vj_parallel_create(VjParallelConfig config) {
    return vj::runtime::parallel_create_impl(config);
}

void vj_parallel_destroy(VjParallelContext* ctx) {
    vj::runtime::parallel_destroy_impl(ctx);
}

VjParallelContext* vj_parallel_global(void) {
    return vj::runtime::parallel_global_impl();
}

VjParallelArray* vj_parray_create(const void* data, size_t count, size_t element_size) {
    return vj::runtime::parray_create_impl(data, count, element_size);
}

VjParallelArray* vj_parray_wrap(void* data, size_t count, size_t element_size) {
    return vj::runtime::parray_wrap_impl(data, count, element_size);
}

VjParallelArray* vj_parray_alloc(size_t count, size_t element_size) {
    return vj::runtime::parray_alloc_impl(count, element_size);
}

void vj_parray_destroy(VjParallelArray* arr) {
    vj::runtime::parray_destroy_impl(arr);
}

void* vj_parray_get(const VjParallelArray* arr, size_t index) {
    return vj::runtime::parray_get_impl(arr, index);
}

void* vj_parray_data(const VjParallelArray* arr) {
    return vj::runtime::parray_data_impl(arr);
}

size_t vj_parray_count(const VjParallelArray* arr) {
    return vj::runtime::parray_count_impl(arr);
}

bool vj_parallel_map(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, VjMapFn* func, void* user_data) {
    return vj::runtime::parallel_map_impl(ctx, input, output, func, user_data);
}

bool vj_parallel_map_inplace(VjParallelContext* ctx, VjParallelArray* arr, VjMapFn* func, void* user_data) {
    return vj::runtime::parallel_map_inplace_impl(ctx, arr, func, user_data);
}

VjParallelArray* vj_parallel_filter(VjParallelContext* ctx, const VjParallelArray* input, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_filter_impl(ctx, input, predicate, user_data);
}

size_t vj_parallel_count_if(VjParallelContext* ctx, const VjParallelArray* input, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_count_if_impl(ctx, input, predicate, user_data);
}

bool vj_parallel_reduce(VjParallelContext* ctx, const VjParallelArray* input, const void* initial, void* result, VjReduceFn* func, void* user_data) {
    return vj::runtime::parallel_reduce_impl(ctx, input, initial, result, func, user_data);
}

bool vj_parallel_scan_exclusive(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, const void* initial, VjScanFn* func, void* user_data) {
    return vj::runtime::parallel_scan_exclusive_impl(ctx, input, output, initial, func, user_data);
}

bool vj_parallel_scan_inclusive(VjParallelContext* ctx, const VjParallelArray* input, VjParallelArray* output, VjScanFn* func, void* user_data) {
    return vj::runtime::parallel_scan_inclusive_impl(ctx, input, output, func, user_data);
}

bool vj_parallel_foreach(VjParallelContext* ctx, VjParallelArray* arr, VjForEachFn* func, void* user_data) {
    return vj::runtime::parallel_foreach_impl(ctx, arr, func, user_data);
}

bool vj_parallel_for(VjParallelContext* ctx, size_t start, size_t end, void (*func)(size_t index, void* user_data), void* user_data) {
    return vj::runtime::parallel_for_impl(ctx, start, end, func, user_data);
}

bool vj_parallel_sort(VjParallelContext* ctx, VjParallelArray* arr, VjCompareFn* compare, void* user_data) {
    return vj::runtime::parallel_sort_impl(ctx, arr, compare, user_data);
}

bool vj_parallel_stable_sort(VjParallelContext* ctx, VjParallelArray* arr, VjCompareFn* compare, void* user_data) {
    return vj::runtime::parallel_stable_sort_impl(ctx, arr, compare, user_data);
}

bool vj_parallel_is_sorted(VjParallelContext* ctx, const VjParallelArray* arr, VjCompareFn* compare, void* user_data) {
    return vj::runtime::parallel_is_sorted_impl(ctx, arr, compare, user_data);
}

size_t vj_parallel_find_if(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_find_if_impl(ctx, arr, predicate, user_data);
}

bool vj_parallel_any_of(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_any_of_impl(ctx, arr, predicate, user_data);
}

bool vj_parallel_all_of(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_all_of_impl(ctx, arr, predicate, user_data);
}

bool vj_parallel_none_of(VjParallelContext* ctx, const VjParallelArray* arr, VjFilterFn* predicate, void* user_data) {
    return vj::runtime::parallel_none_of_impl(ctx, arr, predicate, user_data);
}

bool vj_parallel_generate(VjParallelContext* ctx, VjParallelArray* arr, VjGenerateFn* generator, void* user_data) {
    return vj::runtime::parallel_generate_impl(ctx, arr, generator, user_data);
}

bool vj_parallel_fill(VjParallelContext* ctx, VjParallelArray* arr, const void* value) {
    return vj::runtime::parallel_fill_impl(ctx, arr, value);
}

bool vj_parallel_iota(VjParallelContext* ctx, VjParallelArray* arr, int64_t start) {
    return vj::runtime::parallel_iota_impl(ctx, arr, start);
}

VjParallelRange vj_range(size_t start, size_t end) {
    return vj::runtime::range_impl(start, end);
}

VjParallelRange vj_range_step(size_t start, size_t end, size_t step) {
    return vj::runtime::range_step_impl(start, end, step);
}

size_t vj_range_split(VjParallelRange range, size_t num_chunks, VjParallelRange* chunks) {
    return vj::runtime::range_split_impl(range, num_chunks, chunks);
}

int64_t vj_parallel_sum_i64(VjParallelContext* ctx, const int64_t* data, size_t count) {
    return vj::runtime::parallel_sum_i64_impl(ctx, data, count);
}

double vj_parallel_sum_f64(VjParallelContext* ctx, const double* data, size_t count) {
    return vj::runtime::parallel_sum_f64_impl(ctx, data, count);
}

int64_t vj_parallel_min_i64(VjParallelContext* ctx, const int64_t* data, size_t count) {
    return vj::runtime::parallel_min_i64_impl(ctx, data, count);
}

int64_t vj_parallel_max_i64(VjParallelContext* ctx, const int64_t* data, size_t count) {
    return vj::runtime::parallel_max_i64_impl(ctx, data, count);
}

double vj_parallel_dot_product(VjParallelContext* ctx, const double* a, const double* b, size_t count) {
    return vj::runtime::parallel_dot_product_impl(ctx, a, b, count);
}

VjPipeline* vj_pipeline_create(void) {
    return vj::runtime::pipeline_create_impl();
}

bool vj_pipeline_add_map(VjPipeline* pipeline, VjMapFn* func, size_t output_size, void* user_data) {
    return vj::runtime::pipeline_add_map_impl(pipeline, func, output_size, user_data);
}

bool vj_pipeline_add_filter(VjPipeline* pipeline, VjFilterFn* func, void* user_data) {
    return vj::runtime::pipeline_add_filter_impl(pipeline, func, user_data);
}

bool vj_pipeline_add_foreach(VjPipeline* pipeline, VjForEachFn* func, void* user_data) {
    return vj::runtime::pipeline_add_foreach_impl(pipeline, func, user_data);
}

VjParallelArray* vj_pipeline_execute(VjPipeline* pipeline, VjParallelContext* ctx, const VjParallelArray* input) {
    return vj::runtime::pipeline_execute_impl(pipeline, ctx, input);
}

void vj_pipeline_destroy(VjPipeline* pipeline) {
    vj::runtime::pipeline_destroy_impl(pipeline);
}

bool vj_parallel_copy(VjParallelContext* ctx, void* dest, const void* src, size_t count, size_t element_size) {
    return vj::runtime::parallel_copy_impl(ctx, dest, src, count, element_size);
}

VjParallelArray* vj_parallel_clone(VjParallelContext* ctx, const VjParallelArray* arr) {
    return vj::runtime::parallel_clone_impl(ctx, arr);
}

VjParallelStats vj_parallel_stats(const VjParallelContext* ctx) {
    return vj::runtime::parallel_stats_impl(ctx);
}

void vj_parallel_reset_stats(VjParallelContext* ctx) {
    vj::runtime::parallel_reset_stats_impl(ctx);
}
