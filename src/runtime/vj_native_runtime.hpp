/**
 * @file vj_native_runtime.hpp
 * @brief Native runtime for VJ compiled executables
 *
 * Provides C implementations of all VJ builtin functions for use by
 * LLVM-compiled native executables.
 *
 * Native strings are first-class runtime objects with explicit length.
 * They are exposed here as opaque pointers so the LLVM/native path no longer
 * depends on C-string `strlen`/`strcmp` semantics.
 */

#ifndef VJ_NATIVE_RUNTIME_HPP
#define VJ_NATIVE_RUNTIME_HPP

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "vj/async.hpp"
#include "vj/runtime/vj_http_execution_frame.hpp"

extern "C" {

/* L5 native worker execution budget hooks. Generated native code calls the
 * tick once per translated IR instruction; the worker owns the thread-local
 * budget and reports the exact executed tick count after the call returns. */
void vj_l5_native_budget_set(uint64_t max_instructions);
void vj_l5_native_allocation_budget_set(uint64_t max_allocations);
void vj_l5_native_allocation_count_reset(void);
bool vj_l5_native_allocation_limit_exceeded(void);
void vj_l5_native_cancel_flag_set(const volatile uint8_t* flag);
bool vj_l5_native_tick(void);
uint64_t vj_l5_native_instruction_count(void);
void vj_native_feedback_mark_hot(void);
void vj_native_feedback_callsite(const char* callee_name, int64_t source_line);
void vj_native_feedback_branch(int64_t taken, int64_t backedge,
                               int64_t source_line);
void vj_native_feedback_boundary(const char* event);

struct VjNativeString {
    int64_t length;
    char chars[1];
};

VjNativeString* vj_string_from_bytes(const char* data, int64_t len);
const char* vj_native_string_data(const VjNativeString* s);
int64_t vj_native_string_length(const VjNativeString* s);

// ============================================================================
// I/O Functions
// ============================================================================
void vj_print_int(int64_t v);
void vj_print_float(double v);
void vj_print_str(const VjNativeString* s);
void vj_print_bool(int64_t v);
void vj_print_any(int64_t value_bits);
void vj_println_int(int64_t v);
void vj_println_float(double v);
void vj_println_str(const VjNativeString* s);
void vj_println_bool(int64_t v);
void vj_println_any(int64_t value_bits);
void vj_println_void(void);
void vj_eprint_int(int64_t v);
void vj_eprint_float(double v);
void vj_eprint_str(const VjNativeString* s);
void vj_eprint_bool(int64_t v);
void vj_eprint_any(int64_t value_bits);
void vj_eprintln_int(int64_t v);
void vj_eprintln_float(double v);
void vj_eprintln_str(const VjNativeString* s);
void vj_eprintln_bool(int64_t v);
void vj_eprintln_any(int64_t value_bits);
void vj_flush(void);
void vj_clear(void);
VjNativeString* vj_readln(void);

// ============================================================================
// System / Reflection / Conversion
// ============================================================================
double vj_clock(void);
int64_t vj_str_len(const VjNativeString* s);
VjNativeString* vj_int_to_str(int64_t v);
VjNativeString* vj_float_to_str(double v);
VjNativeString* vj_bool_to_str(int64_t v);
VjNativeString* vj_any_to_str(int64_t value_bits);
VjNativeString* vj_unbox_string_value(int64_t value_bits);
int64_t vj_unbox_int_value(int64_t value_bits);
double vj_unbox_float_value(int64_t value_bits);
bool vj_unbox_bool_value(int64_t value_bits);
int64_t vj_array_coerce_float_elements(int64_t value_bits, int64_t array_depth);
bool vj_value_truthy_native(int64_t value_bits);
VjNativeString* vj_string_callable_name(int64_t value_bits);
int64_t vj_reflect_type_id(int64_t value_bits);
VjNativeString* vj_reflect_definition_module(void);
int64_t vj_reflect_type_id_authorized(int64_t value_bits);
int64_t vj_reflect_type_by_name_authorized(const VjNativeString* name);
int64_t vj_reflect_authorized_field_count(int64_t type_id);
int64_t vj_reflect_type_by_name(const VjNativeString* name);
int64_t vj_reflect_type_artifact_id(int64_t type_id);
int64_t vj_reflect_type_artifact_identity(int64_t type_id);
VjNativeString* vj_reflect_type_name(int64_t value_bits);
VjNativeString* vj_reflect_type_name_by_id(int64_t type_id);
VjNativeString* vj_reflect_kind_by_type_id(int64_t type_id);
int64_t vj_reflect_type_element_id(int64_t type_id);
int64_t vj_reflect_type_key_id(int64_t type_id);
int64_t vj_reflect_type_value_id(int64_t type_id);
int64_t vj_reflect_type_parent_id(int64_t type_id);
int64_t vj_reflect_type_parent_count(int64_t type_id);
int64_t vj_reflect_type_parent_id_at(int64_t type_id, int64_t index);
int64_t vj_reflect_type_reachable_count(int64_t type_id);
int64_t vj_reflect_type_reachable_id_at(int64_t type_id, int64_t index);
VjNativeString* vj_reflect_type_documentation(int64_t type_id);
int64_t vj_reflect_type_source_start_offset(int64_t type_id);
int64_t vj_reflect_type_source_end_offset(int64_t type_id);
VjNativeString* vj_reflect_kind_of(int64_t value_bits);
VjNativeString* vj_reflect_value_category(int64_t value_bits);
bool vj_reflect_is(int64_t value_bits, int64_t type_id);
bool vj_reflect_is_assignable(int64_t value_bits, int64_t target_type_id);
int64_t vj_reflect_field_count(int64_t type_id);
VjNativeString* vj_reflect_field_name(int64_t type_id, int64_t index);
VjNativeString* vj_reflect_field_documentation(int64_t type_id, int64_t index);
int64_t vj_reflect_field_default_kind(int64_t type_id, int64_t index);
int64_t vj_reflect_field_default_source_line(int64_t type_id, int64_t index);
int64_t vj_reflect_field_default_source_column(int64_t type_id, int64_t index);
int64_t vj_reflect_field_default_source_offset(int64_t type_id, int64_t index);
int64_t vj_reflect_field_default_source_end_offset(int64_t type_id, int64_t index);
int64_t vj_reflect_field_type_id(int64_t type_id, int64_t index);
int64_t vj_reflect_field_visibility(int64_t type_id, int64_t index);
int64_t vj_reflect_field_get(int64_t type_id, int64_t index, int64_t receiver_bits);
int64_t vj_reflect_authorized_field_get(int64_t type_id, int64_t index, int64_t receiver_bits);
int64_t vj_reflect_field_set(int64_t type_id, int64_t index, int64_t receiver_bits,
                             int64_t value_bits);
int64_t vj_reflect_authorized_field_set(int64_t type_id, int64_t index, int64_t receiver_bits,
                                        int64_t value_bits);
int64_t vj_reflect_construct(int64_t type_id, int64_t values_bits);
int64_t vj_reflect_method_count(int64_t type_id);
VjNativeString* vj_reflect_method_name(int64_t type_id, int64_t index);
VjNativeString* vj_reflect_method_documentation(int64_t type_id, int64_t index);
int64_t vj_reflect_method_function_id(int64_t type_id, int64_t index);
int64_t vj_reflect_parameter_count(int64_t type_id);
VjNativeString* vj_reflect_parameter_name(int64_t type_id, int64_t index);
int64_t vj_reflect_parameter_constraint_type_id(int64_t type_id, int64_t index);
int64_t vj_reflect_parameter_default_type_id(int64_t type_id, int64_t index);
int64_t vj_reflect_argument_count(int64_t type_id);
int64_t vj_reflect_argument_type_id(int64_t type_id, int64_t index);
int64_t vj_reflect_variant_count(int64_t type_id);
VjNativeString* vj_reflect_variant_name(int64_t type_id, int64_t index);
int64_t vj_reflect_variant_payload_type_id(int64_t type_id, int64_t index);
int64_t vj_reflect_variant_payload_count(int64_t type_id, int64_t index);
int64_t vj_reflect_variant_payload_type_id_at(int64_t type_id, int64_t index,
                                               int64_t payload_index);
int64_t vj_reflect_module_by_name(const VjNativeString* name);
int64_t vj_reflect_module_of_type(int64_t type_id);
VjNativeString* vj_reflect_module_name(int64_t module_id);
VjNativeString* vj_reflect_module_path(int64_t module_id);
VjNativeString* vj_reflect_module_documentation(int64_t module_id);
int64_t vj_reflect_module_source_length(int64_t module_id);
int64_t vj_reflect_module_source_identity(int64_t module_id);
VjNativeString* vj_reflect_module_source_slice(int64_t module_id, int64_t start, int64_t end);
int64_t vj_reflect_module_artifact_id(int64_t module_id);
int64_t vj_reflect_module_artifact_identity(int64_t module_id);
int64_t vj_reflect_module_export_count(int64_t module_id);
VjNativeString* vj_reflect_module_export_name(int64_t module_id, int64_t index);
VjNativeString* vj_reflect_module_export_origin_module(int64_t module_id, int64_t index);
VjNativeString* vj_reflect_module_export_origin_name(int64_t module_id, int64_t index);
int64_t vj_reflect_module_export_kind(int64_t module_id, int64_t index);
int64_t vj_reflect_module_export_type_id(int64_t module_id, int64_t index);
int64_t vj_reflect_module_export_function_id(int64_t module_id, int64_t index);
int64_t vj_reflect_function_by_name(const VjNativeString* name);
int64_t vj_reflect_function_candidate_count(const VjNativeString* name);
int64_t vj_reflect_function_candidate_id(const VjNativeString* name, int64_t index);
int64_t vj_reflect_function_select(const VjNativeString* name, int64_t values_bits);
int64_t vj_reflect_call_by_name(const VjNativeString* name, int64_t values_bits);
VjNativeString* vj_reflect_function_name(int64_t function_id);
int64_t vj_reflect_function_return_type_id(int64_t function_id);
int64_t vj_reflect_function_flags(int64_t function_id);
VjNativeString* vj_reflect_function_source_file(int64_t function_id);
int64_t vj_reflect_function_source_start_offset(int64_t function_id);
int64_t vj_reflect_function_source_end_offset(int64_t function_id);
VjNativeString* vj_reflect_function_documentation(int64_t function_id);
int64_t vj_reflect_function_debug_line_count(int64_t function_id);
int64_t vj_reflect_function_debug_pc(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_line(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_count(int64_t function_id);
VjNativeString* vj_reflect_function_debug_local_name(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_type_index(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_type_id(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_slot(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_start_pc(int64_t function_id, int64_t index);
int64_t vj_reflect_function_debug_local_end_pc(int64_t function_id, int64_t index);
int64_t vj_reflect_function_capture_count(int64_t function_id);
VjNativeString* vj_reflect_function_capture_name(int64_t function_id, int64_t index);
int64_t vj_reflect_function_capture_type_id(int64_t function_id, int64_t index);
int64_t vj_reflect_function_artifact_id(int64_t function_id);
int64_t vj_reflect_function_artifact_identity(int64_t function_id);
bool vj_reflect_function_is_callable(int64_t function_id);
int64_t vj_reflect_function_call_count(int64_t function_id);
int64_t vj_reflect_function_total_time_ns(int64_t function_id);
int64_t vj_reflect_call0(int64_t callable_bits);
int64_t vj_reflect_call1(int64_t callable_bits, int64_t arg_bits);
int64_t vj_reflect_call(int64_t callable_bits, int64_t values_bits);
int64_t vj_reflect_method_call(int64_t type_id, int64_t method_index,
                               int64_t receiver_bits, int64_t values_bits);
int64_t vj_reflect_function_visibility(int64_t function_id);
int64_t vj_reflect_function_parameter_count(int64_t function_id);
VjNativeString* vj_reflect_function_parameter_name(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_type_id(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_flags(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_default_kind(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_default_source_line(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_default_source_column(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_default_source_offset(int64_t function_id, int64_t index);
int64_t vj_reflect_function_parameter_default_source_end_offset(int64_t function_id, int64_t index);
int64_t vj_reflect_frame_count(void);
int64_t vj_reflect_frame_function_id(int64_t depth);
VjNativeString* vj_reflect_frame_name(int64_t depth);
VjNativeString* vj_reflect_frame_source_file(int64_t depth);
int64_t vj_reflect_frame_local_count(int64_t depth);
VjNativeString* vj_reflect_frame_local_name(int64_t depth, int64_t index);
int64_t vj_reflect_frame_local_value(int64_t depth, int64_t index);
int64_t vj_reflect_frame_capture_count(int64_t depth);
VjNativeString* vj_reflect_frame_capture_name(int64_t depth, int64_t index);
int64_t vj_reflect_frame_capture_value(int64_t depth, int64_t index);
void vj_native_introspection_frame_enter(const char* function_name,
                                        int64_t capture_count,
                                        const int64_t* capture_values);
void vj_native_introspection_local_store(const char* local_name, int64_t value_bits);
void vj_native_introspection_frame_leave(void);
int64_t vj_float_to_int(double v);
double vj_int_to_float(int64_t v);
bool vj_any_equals(int64_t lhs_bits, int64_t rhs_bits);
void vj_native_throw(int64_t value_bits);
void vj_native_throw_typed(int64_t value_bits, int64_t type_hint);
void vj_native_throw_fs_error(int64_t error_object_handle, const VjNativeString* message);
void vj_native_throw_db_error(int64_t error_object_handle, const VjNativeString* message);
void vj_native_throw_net_error(int64_t error_object_handle, const VjNativeString* message);
void vj_native_try_push(void* jump_buffer);
void vj_native_try_pop(void);
int64_t vj_native_exception_value(void);
void vj_native_clear_exception(void);
void vj_native_mark_exception(void);
void vj_native_mark_rethrow_after_pop(void);
void vj_native_rethrow_pending(void);

// ============================================================================
// Math Functions
// ============================================================================
double vj_math_sin(double x);
double vj_math_cos(double x);
double vj_math_tan(double x);
double vj_math_asin(double x);
double vj_math_acos(double x);
double vj_math_atan(double x);
double vj_math_sqrt(double x);
double vj_math_pow(double base, double exp);
double vj_math_abs(double x);
int64_t vj_math_abs_int(int64_t x);
double vj_math_floor(double x);
double vj_math_ceil(double x);
double vj_math_round(double x);
double vj_math_ln(double x);
double vj_math_log10(double x);
double vj_math_log2(double x);
double vj_math_exp(double x);
bool vj_math_seed(int64_t value);
double vj_math_random(void);
int64_t vj_math_random_int(int64_t min_val, int64_t max_val);

// ============================================================================
// String Functions
// ============================================================================
VjNativeString* vj_string_concat(const VjNativeString* a, const VjNativeString* b);
VjNativeString* vj_string_concat_parts(int64_t array_bits);
VjNativeString* vj_string_char_at(const VjNativeString* s, int64_t index);
VjNativeString* vj_string_substring(const VjNativeString* s, int64_t start, int64_t end);
int64_t vj_string_index_of(const VjNativeString* haystack, const VjNativeString* needle);
VjNativeString* vj_string_replace(const VjNativeString* s, const VjNativeString* old_sub, const VjNativeString* new_sub);
VjNativeString* vj_string_to_upper(const VjNativeString* s);
VjNativeString* vj_string_to_lower(const VjNativeString* s);
VjNativeString* vj_string_trim(const VjNativeString* s);
VjNativeString* vj_string_normalize(const VjNativeString* s, const VjNativeString* form);
int64_t vj_string_split(const VjNativeString* s, const VjNativeString* delim);
bool vj_string_starts_with(const VjNativeString* s, const VjNativeString* prefix);
bool vj_string_ends_with(const VjNativeString* s, const VjNativeString* suffix);
bool vj_string_contains(const VjNativeString* haystack, const VjNativeString* needle);
bool vj_string_equals(const VjNativeString* a, const VjNativeString* b);

// ============================================================================
// Dynamic Array Functions (int64_t handle = pointer to VjDynArray)
// ============================================================================
int64_t vj_array_new(void);
int64_t vj_array_new_sized(int64_t size);
int64_t vj_array_new_with_capacity(int64_t capacity);
int64_t vj_array_new_typed_db_rows_with_capacity(int64_t capacity);
int64_t vj_array_reserve(int64_t h, int64_t capacity);
int64_t vj_array_push(int64_t h, int64_t val);
int64_t vj_array_push_typed_fields(int64_t h, int64_t field_count, int64_t type_id,
                                   const int64_t* values);
int64_t vj_array_push_typed_fields_raw(int64_t h, int64_t field_count, int64_t type_id,
                                       const int64_t* values,
                                       VjNativeString* const* raw_strings);
int64_t vj_array_push_typed_db_row(int64_t h, int64_t result_id, int64_t field_count,
                                   int64_t type_id, const int64_t* field_specs);
int64_t vj_array_push_typed_db_row_direct(int64_t h, int64_t result_id, int64_t field_count,
                                          int64_t type_id, const int64_t* field_specs);
int64_t vj_array_enable_typed_db_row_stream(int64_t h, int64_t field_count, int64_t type_id,
                                            const int64_t* field_specs);
int64_t vj_array_pop(int64_t h);
int64_t vj_array_len(int64_t h);
bool vj_array_is_handle(int64_t h);
int64_t vj_array_get_at(int64_t h, int64_t idx);
int64_t vj_array_set(int64_t h, int64_t idx, int64_t val);
int64_t vj_array_contains(int64_t h, int64_t val);
int64_t vj_array_sort(int64_t h);
int64_t vj_array_reverse(int64_t h);
int64_t vj_array_slice(int64_t h, int64_t start, int64_t end);

// Collection iterator functions used by native lowering.
int64_t vj_iterator_new_native(int64_t collection);
int64_t vj_iterator_new_string_native(const VjNativeString* collection);
bool vj_iterator_next_native(int64_t iterator, int64_t* out_value);
void vj_iterator_close_native(int64_t iterator);

// ============================================================================
// Dynamic Object/Struct Functions (int64_t handle)
// ============================================================================
int64_t vj_rt_object_new(int64_t field_count);
int64_t vj_rt_object_new_typed(int64_t field_count, int64_t type_id);
int64_t vj_rt_object_field_count(int64_t h);
int64_t vj_rt_object_type_id(int64_t h);
VjNativeString* vj_rt_object_get_field_name(int64_t h, int64_t field_idx);
int64_t vj_rt_object_get_field(int64_t h, int64_t field_idx);
int64_t vj_rt_value_is_type(int64_t value_bits, int64_t type_id);
int64_t vj_rt_object_set_field(int64_t h, int64_t field_idx, int64_t value);
int64_t vj_rt_object_set_field_name(int64_t h, int64_t field_idx, const char* name);
int64_t vj_rt_object_set_static_field_name(int64_t h, int64_t field_idx, const char* name);
int64_t vj_rt_object_get_field_by_name(int64_t h, const VjNativeString* name);
int64_t vj_rt_http_request_frame_get_field_length(int64_t h, int64_t field_idx,
                                                  int64_t type_id);
bool vj_rt_http_request_frame_get_secure(int64_t h, int64_t type_id);
bool vj_rt_http_request_frame_hostname_is_local(int64_t h, int64_t type_id);
VjNativeString* vj_rt_http_request_frame_get_header(int64_t h, const VjNativeString* name,
                                                    int64_t type_id);
VjNativeString* vj_rt_http_request_frame_get_header_trimmed(
    int64_t h, const VjNativeString* name, int64_t type_id);
bool vj_rt_http_request_frame_header_has_trimmed_text(
    int64_t h, const VjNativeString* name, int64_t type_id);
VjNativeString* vj_rt_http_request_frame_get_param(
    int64_t h, const VjNativeString* name, int64_t type_id);
VjNativeString* vj_rt_http_request_frame_get_param_trimmed(
    int64_t h, const VjNativeString* name, int64_t type_id);

// Native aggregate lifetime ownership. Cleanup is idempotent and is also
// registered automatically for native executable process shutdown.
// The cleanup entry point is a native C++20 declaration.

void vj_native_runtime_cleanup(void);

size_t vj_native_runtime_live_dynamic_arrays(void);
size_t vj_native_runtime_live_dynamic_objects(void);
size_t vj_native_runtime_live_boxed_objects(void);
size_t vj_native_runtime_live_iterators(void);
size_t vj_native_runtime_live_interfaces(void);
size_t vj_native_runtime_live_async_roots(void);
size_t vj_native_runtime_live_returned_roots(void);
size_t vj_native_runtime_live_stored_roots(void);
bool vj_native_global_store(int64_t* slot, int64_t value_bits);
size_t vj_native_runtime_request_scope_end_calls(void);
size_t vj_native_runtime_request_scope_released_roots(void);
size_t vj_native_runtime_request_scope_destroyed_boxed(void);
size_t vj_native_runtime_request_scope_destroyed_arrays(void);
size_t vj_native_runtime_request_scope_destroyed_objects(void);
size_t vj_native_runtime_request_scope_promoted_boxed(void);
size_t vj_native_runtime_request_scope_escaped_arrays(void);
size_t vj_native_runtime_request_scope_escaped_objects(void);
size_t vj_native_runtime_request_scope_recycled_arrays(void);
size_t vj_native_runtime_request_scope_recycled_objects(void);
size_t vj_native_runtime_request_scope_reused_arrays(void);
size_t vj_native_runtime_request_scope_reused_objects(void);
size_t vj_native_runtime_request_scope_direct_array_consumptions(void);
void vj_native_runtime_release_returned_value(int64_t value_bits);
void vj_native_track_returned_value(int64_t value_bits);
bool vj_native_argument_scope_request_active(void);
void vj_native_argument_scope_begin(const int64_t* values, int64_t count);
void vj_native_argument_scope_end(const int64_t* values, int64_t count);
VjAsyncOwnership vj_native_async_ownership(void);
VjAsyncTaskArgOwnership vj_native_async_task_arg_ownership(void);

// ============================================================================
// Native VJ task ABI
// ============================================================================
// Native task values are deliberately not VM object pointers.  The native
// runtime owns a process-local token registry; the token is transported
// through VJ's i64/any ABI and is invalid when it is zero.  The registry and
// its lifetime rules are implemented by the later task scheduling layer.
using VjNativeTaskHandle = uint64_t;

#define VJ_NATIVE_TASK_HANDLE_INVALID ((VjNativeTaskHandle)0)

enum VjNativeTaskState {
    VJ_NATIVE_TASK_PENDING = 0,
    VJ_NATIVE_TASK_RUNNING = 1,
    VJ_NATIVE_TASK_READY = 2,
    VJ_NATIVE_TASK_REJECTED = 3,
    VJ_NATIVE_TASK_CANCELLED = 4,
    VJ_NATIVE_TASK_TIMEOUT = 5,
};

// The submission boundary receives an already-owned native closure handle.
// The callee owns the argument snapshot after admission; the caller may
// release its temporary argument storage immediately after submission.
struct VjNativeTaskSubmission {
    void* callable;
    int64_t arg_count;
    const int64_t* args;
};

VjNativeTaskHandle vj_native_task_spawn(void* callable);
int64_t vj_native_task_stackless_mode(void);
void vj_native_task_stackless_set_state(int64_t state);
int64_t vj_native_task_stackless_resume_state(void);
int64_t vj_native_task_stackless_resume_kind(void);
void* vj_native_task_stackless_slot(int64_t index);
void* vj_native_task_stackless_slot_sized(int64_t index, int64_t size_bytes);
void vj_native_task_stackless_store(int64_t index, int64_t value_bits);
int64_t vj_native_task_stackless_await(void* future);
int64_t vj_native_task_stackless_resume_error(void);
VjNativeTaskHandle vj_native_task_spawn_opts(void* callable, int64_t close_on_cancel,
                                             int64_t close_files_array);
VjNativeTaskHandle vj_native_task_timer(int64_t delay_ms);
VjNativeTaskHandle vj_native_task_pool_result(int64_t result);
VjNativeTaskHandle vj_native_task_tcp_loopback(void);
VjNativeTaskHandle vj_native_task_udp_loopback(void);
size_t vj_native_task_pump(size_t max_tasks);
bool vj_native_task_is_owner_thread(void);
bool vj_native_task_is_task(VjNativeTaskHandle handle);
bool vj_native_task_close(VjNativeTaskHandle handle);
int64_t vj_native_task_state(VjNativeTaskHandle handle);
bool vj_native_task_is_ready(VjNativeTaskHandle handle);
int64_t vj_native_task_wait_for(VjNativeTaskHandle handle, int64_t timeout_ms);
bool vj_native_task_cancel(VjNativeTaskHandle handle);
bool vj_native_task_is_cancelled(VjNativeTaskHandle handle);
uint64_t vj_native_task_create_cancellation_token(void);
uint64_t vj_native_task_create_cancellation_token_after(int64_t delay_ms);
bool vj_native_task_is_cancellation_token(uint64_t handle);
bool vj_native_task_cancel_token(uint64_t handle);
bool vj_native_task_is_token_cancelled(uint64_t handle);
bool vj_native_task_close_cancellation_token(uint64_t handle);
size_t vj_native_runtime_live_task_handles(void);

// Node-aligned event loop (nextTick / microtask / macrotask).
bool vj_native_next_tick(void* callable);
bool vj_native_queue_microtask(void* callable);
bool vj_native_set_timeout(void* callable, int64_t delay_ms);
bool vj_native_set_immediate(void* callable);
int64_t vj_native_event_loop_drain_once(void);
int64_t vj_native_event_loop_drain_until_idle(void);

/** After main-turn drain: flush unhandled rejections (may exit fail-closed). */
// Promise and host hooks use native C++20 linkage.
void vj_native_host_finish_main_turn(void);

/** Install `process.onUnhandledRejection` handler (callable bits; 0 clears). */
bool vj_native_process_on_unhandled_rejection(int64_t handler_bits);
int64_t vj_native_event_loop_next_tick_pending(void);
int64_t vj_native_event_loop_microtask_pending(void);

// Language Promise (Phase 2 / P1–P2). Distinct from async.h VjPromise.
int64_t vj_native_promise_new(void);
bool vj_native_promise_resolve(int64_t handle, int64_t value_bits);
bool vj_native_promise_reject(int64_t handle, int64_t reason_bits);
int64_t vj_native_promise_then(int64_t handle, int64_t on_fulfilled_bits,
                               int64_t on_rejected_bits);
int64_t vj_native_promise_finally(int64_t handle, int64_t on_finally_bits);
VjNativeString* vj_native_promise_state(int64_t handle);
int64_t vj_native_promise_result(int64_t handle);
bool vj_native_promise_is_promise(int64_t handle);
/** P4: run async body callable; return Promise bits (not a task handle). */
int64_t vj_native_promise_from_async_body(void* callable);
int64_t vj_native_promise_from_async_tail_call(void* callable);
/** Owner wait until Promise settles; throws on rejection. */
int64_t vj_native_promise_wait_settled(int64_t handle);
/** A1: language await — Promise/task/plain value → settled bits (throws on reject). */
int64_t vj_native_promise_await_value(int64_t value_bits);
int64_t vj_native_promise_stackless_await_value(int64_t value_bits);
int64_t vj_native_promise_stackless_resume_value(void);
int64_t vj_native_promise_stackless_await_call(int64_t callable_bits);

struct VjNativeAsyncError;
// Only VjNativeAsyncError values created below are owned by the native hooks.
// Other external error pointers remain opaque, non-owning payloads and are
// never dereferenced or released by the native runtime.
VjNativeAsyncError* vj_native_async_error_create(uint64_t value_bits);
void vj_native_async_error_release(VjNativeAsyncError* error);
size_t vj_native_runtime_live_async_errors(void);

// ============================================================================
// File System Functions
// ============================================================================
VjNativeString* vj_native_path_normalize(const VjNativeString* path);
VjNativeString* vj_native_path_join(const VjNativeString* base, const VjNativeString* path);
VjNativeString* vj_native_path_relative(const VjNativeString* base, const VjNativeString* target);
VjNativeString* vj_native_path_dirname(const VjNativeString* path);
VjNativeString* vj_native_path_basename(const VjNativeString* path);
VjNativeString* vj_native_path_extension(const VjNativeString* path);
VjNativeString* vj_native_path_validate(const VjNativeString* path);
VjNativeString* vj_native_path_stem(const VjNativeString* path);
VjNativeString* vj_native_path_with_extension(const VjNativeString* path,
                                              const VjNativeString* extension);
bool vj_native_path_is_absolute(const VjNativeString* path);
bool vj_native_path_is_relative(const VjNativeString* path);
bool vj_native_path_has_extension(const VjNativeString* path, const VjNativeString* extension);
bool vj_native_path_equals(const VjNativeString* path, const VjNativeString* other);
bool vj_native_path_starts_with(const VjNativeString* path, const VjNativeString* prefix);
VjNativeString* vj_native_path_resolve_within(const VjNativeString* root, const VjNativeString* child);
VjNativeString* vj_native_path_resolve_symlinks(const VjNativeString* path);

VjNativeString* vj_fs_read_file(const VjNativeString* path);
int64_t vj_fs_read_async(const VjNativeString* path);
int64_t vj_fs_write_async(const VjNativeString* path, const VjNativeString* content);
int64_t vj_fs_list_dir_async(const VjNativeString* path);
int64_t vj_fs_read_dir(const VjNativeString* path);
int64_t vj_fs_open(const VjNativeString* path, const VjNativeString* mode);
int64_t vj_fs_open_checked(const VjNativeString* path, const VjNativeString* mode);
int64_t vj_fs_open_dir(const VjNativeString* path);
int64_t vj_fs_open_dir_checked(const VjNativeString* path);
bool vj_fs_close_handle(int64_t handle);
int64_t vj_fs_close_handle_checked(int64_t handle);
VjNativeString* vj_fs_read_chunk(int64_t handle, int64_t max_bytes);
VjNativeString* vj_fs_read_chunk_checked(int64_t handle, int64_t max_bytes);
int64_t vj_fs_write_chunk(int64_t handle, const VjNativeString* content);
int64_t vj_fs_write_chunk_checked(int64_t handle, const VjNativeString* content);
bool vj_fs_flush_handle(int64_t handle);
bool vj_fs_flush_handle_checked(int64_t handle);
bool vj_fs_seek(int64_t handle, int64_t offset, const VjNativeString* origin);
bool vj_fs_seek_checked(int64_t handle, int64_t offset, const VjNativeString* origin);
int64_t vj_fs_tell(int64_t handle);
int64_t vj_fs_tell_checked(int64_t handle);
bool vj_fs_eof(int64_t handle);
bool vj_fs_eof_checked(int64_t handle);
bool vj_fs_is_open_checked(int64_t handle);
bool vj_fs_is_open(int64_t handle);
bool vj_fs_is_file_handle_checked(int64_t handle);
bool vj_fs_is_file_handle(int64_t handle);
bool vj_fs_is_dir_handle_checked(int64_t handle);
bool vj_fs_is_dir_handle(int64_t handle);
VjNativeString* vj_fs_read_dir_next(int64_t handle);
int64_t vj_fs_write_file(const VjNativeString* path, const VjNativeString* content);
int64_t vj_fs_append_file(const VjNativeString* path, const VjNativeString* content);
int64_t vj_fs_append_file_checked(const VjNativeString* path, const VjNativeString* content);
int64_t vj_fs_exists(const VjNativeString* path);
int64_t vj_fs_exists_checked(const VjNativeString* path);
int64_t vj_fs_mkdir(const VjNativeString* path);
int64_t vj_fs_mkdir_all(const VjNativeString* path);
int64_t vj_fs_permissions(const VjNativeString* path);
int64_t vj_fs_set_permissions(const VjNativeString* path, int64_t mode);
VjNativeString* vj_fs_temp_file(const VjNativeString* prefix, const VjNativeString* suffix);
VjNativeString* vj_fs_temp_dir(const VjNativeString* prefix);
VjNativeString* vj_fs_temp_path(void);
VjNativeString* vj_fs_read_checked(const VjNativeString* path);
int64_t vj_fs_write_checked(const VjNativeString* path, const VjNativeString* content);
int64_t vj_fs_list_dir_checked(const VjNativeString* path);
int64_t vj_fs_mkdir_all_checked(const VjNativeString* path);
int64_t vj_fs_delete_checked(const VjNativeString* path);
int64_t vj_fs_permissions_checked(const VjNativeString* path);
int64_t vj_fs_set_permissions_checked(const VjNativeString* path, int64_t mode);
VjNativeString* vj_fs_temp_file_checked(const VjNativeString* prefix, const VjNativeString* suffix);
VjNativeString* vj_fs_temp_dir_checked(const VjNativeString* prefix);
int64_t vj_fs_remove(const VjNativeString* path);
int64_t vj_fs_is_file(const VjNativeString* path);
int64_t vj_fs_is_dir(const VjNativeString* path);
int64_t vj_fs_file_size(const VjNativeString* path);
int64_t vj_fs_file_size_checked(const VjNativeString* path);
int64_t vj_fs_last_modified(const VjNativeString* path);
int64_t vj_fs_last_modified_checked(const VjNativeString* path);
int64_t vj_fs_is_file_checked(const VjNativeString* path);
int64_t vj_fs_is_dir_checked(const VjNativeString* path);
int64_t vj_fs_copy_file(const VjNativeString* src, const VjNativeString* dst);
int64_t vj_fs_copy_file_checked(const VjNativeString* src, const VjNativeString* dst);
int64_t vj_fs_rename(const VjNativeString* old_path, const VjNativeString* new_path);
int64_t vj_fs_rename_checked(const VjNativeString* old_path, const VjNativeString* new_path);
VjNativeString* vj_fs_absolute_path(const VjNativeString* path);
VjNativeString* vj_fs_script_dir(void);
VjNativeString* vj_fs_script_file(void);
VjNativeString* vj_fs_cwd(void);
int64_t vj_fs_chdir(const VjNativeString* path);

// ============================================================================
// Process / Environment Functions
// ============================================================================
VjNativeString* vj_getenv(const VjNativeString* name);
int64_t vj_setenv(const VjNativeString* name, const VjNativeString* value);
int64_t vj_env_generation(void);

// ============================================================================
// Child process (argv-only; no shell-string defaults)
// ============================================================================
// Native process declarations are outside the legacy C ABI block.
using VjNativeProcessHandle = uint64_t;
#define VJ_NATIVE_PROCESS_HANDLE_INVALID ((VjNativeProcessHandle)0)

VjNativeProcessHandle vj_process_spawn(const VjNativeString* program, int64_t args_array);
VjNativeProcessHandle vj_process_spawn_channel(const VjNativeString* program, int64_t args_array);
int64_t vj_process_run(const VjNativeString* program, int64_t args_array);
int64_t vj_process_wait_for(VjNativeProcessHandle handle, int64_t timeout_ms);
bool vj_process_channel_send(VjNativeProcessHandle handle, const VjNativeString* data);
int64_t vj_process_channel_receive(VjNativeProcessHandle handle, int64_t timeout_ms,
                                   int64_t max_bytes);
bool vj_process_channel_send_frame(VjNativeProcessHandle handle, const VjNativeString* data);
int64_t vj_process_channel_receive_frame(VjNativeProcessHandle handle, int64_t timeout_ms,
                                         int64_t max_bytes);
bool vj_process_has_channel(VjNativeProcessHandle handle);
bool vj_process_close(VjNativeProcessHandle handle);
bool vj_process_terminate(VjNativeProcessHandle handle);
bool vj_process_kill(VjNativeProcessHandle handle);
bool vj_process_is_process(VjNativeProcessHandle handle);
int64_t vj_process_exit(int64_t code);
int64_t vj_args_snapshot(void);

// ============================================================================
// Structured logging (std.log / VJLANG-STDLIB-LAYER-002.2)
// ============================================================================
bool vj_log_emit(const VjNativeString* level, const VjNativeString* logger,
                 const VjNativeString* message);
bool vj_log_set_level(const VjNativeString* level);
VjNativeString* vj_log_get_level(void);
bool vj_log_flush(void);
bool vj_log_configure_default(void);
bool vj_log_use_capture(int64_t enabled);
int64_t vj_log_capture_count(void);
VjNativeString* vj_log_capture_at(int64_t index);
bool vj_log_capture_clear(void);

// ============================================================================
// Binary bytes (std.bytes / VJLANG-STDLIB-LAYER-002.4)
// ============================================================================
int64_t vj_bytes_from_string(const VjNativeString* text);
int64_t vj_bytes_from_base64(const VjNativeString* text);
int64_t vj_bytes_from_hex(const VjNativeString* text);
int64_t vj_bytes_alloc(int64_t length);
int64_t vj_bytes_len(int64_t handle);
bool vj_bytes_is_bytes(int64_t handle);
int64_t vj_bytes_get(int64_t handle, int64_t index);
bool vj_bytes_set(int64_t handle, int64_t index, int64_t byte_val);
int64_t vj_bytes_slice(int64_t handle, int64_t start, int64_t end);
int64_t vj_bytes_concat(int64_t left, int64_t right);
bool vj_bytes_equals(int64_t left, int64_t right);
VjNativeString* vj_bytes_to_string(int64_t handle);
VjNativeString* vj_bytes_to_base64(int64_t handle);
VjNativeString* vj_bytes_to_hex(int64_t handle);

// ============================================================================
// GC diagnostics (std.gc / VJLANG-LT-023.3)
// ============================================================================
int64_t vj_gc_metric(int64_t metric_id);
VjNativeString* vj_gc_export_report(void);

// ============================================================================
// Transport sockets (TCP listener/connection and UDP)
// ============================================================================
using VjNativeSocketHandle = uint64_t;
#define VJ_NATIVE_SOCKET_HANDLE_INVALID ((VjNativeSocketHandle)0)

int64_t vj_native_socket_listen_tcp(const VjNativeString* host, int64_t port);
int64_t vj_native_socket_local_port(VjNativeSocketHandle handle);
int64_t vj_native_socket_accept_tcp(VjNativeSocketHandle handle, int64_t timeout_ms);
int64_t vj_native_socket_connect_tcp(const VjNativeString* host, int64_t port, int64_t timeout_ms);
int64_t vj_native_socket_read_tcp(VjNativeSocketHandle handle, int64_t max_bytes, int64_t timeout_ms);
int64_t vj_native_socket_write_tcp(VjNativeSocketHandle handle, const VjNativeString* data);
bool vj_native_socket_shutdown_write(VjNativeSocketHandle handle);
bool vj_native_socket_close(VjNativeSocketHandle handle);
bool vj_native_socket_is_listener(VjNativeSocketHandle handle);
bool vj_native_socket_is_connection(VjNativeSocketHandle handle);
bool vj_native_socket_is_udp(VjNativeSocketHandle handle);
int64_t vj_native_socket_bind_udp(const VjNativeString* host, int64_t port);
int64_t vj_native_socket_send_to(VjNativeSocketHandle handle, const VjNativeString* data,
                          const VjNativeString* host, int64_t port);
int64_t vj_native_socket_recv_from(VjNativeSocketHandle handle, int64_t max_bytes, int64_t timeout_ms);

// ============================================================================
// Runtime Diagnostics
// ============================================================================
void vj_assert(int64_t condition_bits, const VjNativeString* message);

// ============================================================================
// Time Functions
// ============================================================================
int64_t vj_time_now(void);
int64_t vj_time_epoch(void);
double vj_time_nowMs(void);
void vj_time_sleep(int64_t ms);
VjNativeString* vj_time_format(int64_t timestamp, const VjNativeString* fmt);
VjNativeString* vj_time_format_utc(int64_t timestamp, const VjNativeString* fmt);
int64_t vj_time_parse(const VjNativeString* value, const VjNativeString* fmt);
int64_t vj_time_parse_utc(const VjNativeString* value, const VjNativeString* fmt);
int64_t vj_time_year(void);
int64_t vj_time_month(void);
int64_t vj_time_day(void);
int64_t vj_time_hour(void);
int64_t vj_time_minute(void);
int64_t vj_time_second(void);

// ============================================================================
// HashMap Functions
// ============================================================================
int64_t vj_map_new(void);
int64_t vj_map_set(int64_t id, const VjNativeString* key, const VjNativeString* value);
VjNativeString* vj_map_get(int64_t id, const VjNativeString* key);
int64_t vj_map_has(int64_t id, const VjNativeString* key);
int64_t vj_map_remove(int64_t id, const VjNativeString* key);
int64_t vj_map_size(int64_t id);
VjNativeString* vj_map_keys(int64_t id);
VjNativeString* vj_map_values(int64_t id);
int64_t vj_map_clear(int64_t id);
int64_t vj_map_free(int64_t id);

// Typed VjValue collection primitives. The legacy string-only ABI above is
// retained for compatibility.
int64_t vj_typed_map_new(void);
int64_t vj_typed_map_set(int64_t id, int64_t key_bits, int64_t value_bits);
int64_t vj_typed_map_get(int64_t id, int64_t key_bits);
int64_t vj_typed_map_has(int64_t id, int64_t key_bits);
int64_t vj_typed_map_remove(int64_t id, int64_t key_bits);
int64_t vj_typed_map_size(int64_t id);
int64_t vj_typed_map_keys(int64_t id);
int64_t vj_typed_map_values(int64_t id);
int64_t vj_typed_map_entries(int64_t id);
int64_t vj_typed_map_clear(int64_t id);
int64_t vj_typed_map_free(int64_t id);
int64_t vj_typed_map_equal(int64_t left_id, int64_t right_id);
int64_t vj_typed_set_new(void);
int64_t vj_typed_set_add(int64_t id, int64_t value_bits);
int64_t vj_typed_set_has(int64_t id, int64_t value_bits);
int64_t vj_typed_set_remove(int64_t id, int64_t value_bits);
int64_t vj_typed_set_size(int64_t id);
int64_t vj_typed_set_values(int64_t id);
int64_t vj_typed_set_clear(int64_t id);
int64_t vj_typed_set_free(int64_t id);
int64_t vj_typed_set_equal(int64_t left_id, int64_t right_id);

// ============================================================================
// HashSet Functions
// ============================================================================
int64_t vj_set_new(void);
int64_t vj_set_add(int64_t id, const VjNativeString* value);
int64_t vj_set_has(int64_t id, const VjNativeString* value);
int64_t vj_set_remove(int64_t id, const VjNativeString* value);
int64_t vj_set_size(int64_t id);
VjNativeString* vj_set_values(int64_t id);
int64_t vj_set_clear(int64_t id);
int64_t vj_set_free(int64_t id);

// ============================================================================
// Vector Functions
// ============================================================================
int64_t vj_vec_new(void);
int64_t vj_vec_push(int64_t id, const VjNativeString* value);
VjNativeString* vj_vec_pop(int64_t id);
VjNativeString* vj_vec_get(int64_t id, int64_t index);
int64_t vj_vec_set(int64_t id, int64_t index, const VjNativeString* value);
int64_t vj_vec_size(int64_t id);
int64_t vj_vec_remove(int64_t id, int64_t index);
int64_t vj_vec_clear(int64_t id);
int64_t vj_vec_contains(int64_t id, const VjNativeString* value);
int64_t vj_vec_capacity(int64_t id);
int64_t vj_vec_free(int64_t id);

// ============================================================================
// Network / Express Support Functions
// ============================================================================
VjNativeString* vj_net_http_get(const VjNativeString* url);
VjNativeString* vj_net_http_get_checked(const VjNativeString* url);
VjNativeString* vj_net_http_get_checked_with_timeout(const VjNativeString* url,
                                                     int64_t timeout_ms);
VjNativeString* vj_net_http_get_checked_with_cancellation(
    const VjNativeString* url, uint64_t cancellation_token);
VjNativeString* vj_net_http_post(const VjNativeString* url, const VjNativeString* body,
                                 const VjNativeString* content_type);
VjNativeString* vj_net_http_post_checked(const VjNativeString* url, const VjNativeString* body,
                                         const VjNativeString* content_type);
VjNativeString* vj_net_http_post_checked_with_timeout(const VjNativeString* url,
                                                      const VjNativeString* body,
                                                      const VjNativeString* content_type,
                                                      int64_t timeout_ms);
VjNativeString* vj_net_http_post_checked_with_cancellation(
    const VjNativeString* url, const VjNativeString* body,
    const VjNativeString* content_type, uint64_t cancellation_token);
VjNativeString* vj_net_http_request_checked(const VjNativeString* method, const VjNativeString* url,
                                            const VjNativeString* headers, const VjNativeString* body);
VjNativeString* vj_net_http_request(const VjNativeString* method, const VjNativeString* url,
                                    const VjNativeString* headers,
                                    const VjNativeString* body);
VjNativeString* vj_net_http_request_checked_with_timeout(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    int64_t timeout_ms);
VjNativeString* vj_net_http_request_checked_with_cancellation(
    const VjNativeString* method, const VjNativeString* url,
    const VjNativeString* headers, const VjNativeString* body,
    uint64_t cancellation_token);
int64_t vj_net_http_status(const VjNativeString* url);
int64_t vj_net_http_status_checked_with_timeout(const VjNativeString* url,
                                                int64_t timeout_ms);
int64_t vj_net_http_status_checked_with_cancellation(
    const VjNativeString* url, uint64_t cancellation_token);
int64_t vj_net_listen(const VjNativeString* url);
VjNativeString* vj_net_server_poll(int64_t server_id, int64_t timeout_ms);
int64_t vj_net_server_poll_value(int64_t server_id, int64_t timeout_ms);
bool vj_net_server_run_native_workers(int64_t server_id, int64_t app_bits,
                                      int64_t handler_bits, int64_t worker_count);
VjNativeString* vj_net_http_frame_method(const vj::runtime::VjHttpRequestFrame* frame);
VjNativeString* vj_net_http_frame_path(const vj::runtime::VjHttpRequestFrame* frame);
VjNativeString* vj_net_http_frame_header(const vj::runtime::VjHttpRequestFrame* frame,
                                         const VjNativeString* name);
bool vj_net_http_frame_header_has_trimmed_text(
    const vj::runtime::VjHttpRequestFrame* frame, const VjNativeString* name);
bool vj_net_http_frame_header_equals(const vj::runtime::VjHttpRequestFrame* frame,
                                     const char* name, int64_t name_len,
                                     const char* expected, int64_t expected_len);
VjNativeString* vj_net_http_frame_body(const vj::runtime::VjHttpRequestFrame* frame);
int64_t vj_net_http_frame_body_length(const vj::runtime::VjHttpRequestFrame* frame);
bool vj_net_http_frame_secure(const vj::runtime::VjHttpRequestFrame* frame);
bool vj_net_http_frame_hostname_equals(const vj::runtime::VjHttpRequestFrame* frame,
                                       const char* expected, int64_t expected_len);
bool vj_net_http_response_text(vj::runtime::VjHttpResponseSink* sink, int64_t status,
                               const VjNativeString* headers, const VjNativeString* body);
bool vj_net_http_response_static(vj::runtime::VjHttpResponseSink* sink, int64_t status,
                                 const char* headers, int64_t headers_len,
                                 const char* body, int64_t body_len);
bool vj_net_http_response_frame_path_text(vj::runtime::VjHttpResponseSink* sink,
                                          const vj::runtime::VjHttpRequestFrame* frame,
                                          int64_t status, const char* headers,
                                          int64_t headers_len);
bool vj_net_http_response_frame_header_text(vj::runtime::VjHttpResponseSink* sink,
                                            const vj::runtime::VjHttpRequestFrame* frame,
                                            int64_t status, const char* headers,
                                            int64_t headers_len, const char* name,
                                            int64_t name_len);
bool vj_net_http_response_frame_json_plan(
    vj::runtime::VjHttpResponseSink* sink,
    const vj::runtime::VjHttpRequestFrame* frame, int64_t status,
    const char* headers, int64_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, int64_t field_count);
bool vj_net_http_response_frame_json_plan_with_api_headers(
    vj::runtime::VjHttpResponseSink* sink,
    const vj::runtime::VjHttpRequestFrame* frame, int64_t status,
    const char* headers, int64_t headers_len,
    const vj::runtime::VjHttpJsonFieldPlan* fields, int64_t field_count);
vj::runtime::VjHttpRequestFrame* vj_net_http_direct_request_frame(int64_t handle);
vj::runtime::VjHttpResponseSink* vj_net_http_direct_response_sink(int64_t handle);
bool vj_net_http_direct_response_capability_active(int64_t handle);
int64_t vj_net_http_direct_request_field(int64_t handle, int64_t field_index);
int64_t vj_net_http_direct_request_field_length(int64_t handle, int64_t field_index);
VjNativeString* vj_net_http_direct_request_header(
    int64_t handle, const VjNativeString* name, bool trim);
VjNativeString* vj_net_http_direct_request_query(
    int64_t handle, const VjNativeString* name);
VjNativeString* vj_net_http_direct_request_id(int64_t handle);
void vj_net_register_http_auto_handler(void* ordinary_handler, void* frame_handler,
                                       int64_t kind, const char* tail_param_name,
                                       int64_t tail_param_name_len);
void vj_net_register_http_closure_frame_handler(void* closure_target);
void vj_net_register_http_middleware_handler(
    void* ordinary_handler, void* frame_handler, int64_t decision,
    int64_t error_status, const char* error_message, int64_t error_message_len);
VjNativeString* vj_net_take_poll_body(int64_t server_id, int64_t conn_id);
bool vj_net_server_reply(int64_t server_id, int64_t conn_id, int64_t status,
                         const VjNativeString* headers, const VjNativeString* body);
bool vj_net_server_reply_head(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body);
bool vj_net_server_reply_json(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, int64_t body_bits);
bool vj_net_server_reply_json_head(int64_t server_id, int64_t conn_id, int64_t status,
                                   const VjNativeString* headers, int64_t body_bits);
int64_t vj_net_promote_http_request(int64_t request_bits);
int64_t vj_net_promote_http_response(int64_t response_bits, int64_t request_bits);
int64_t vj_net_response_frame_for_request(int64_t server_id, int64_t conn_id,
                                          int64_t request_bits);
int64_t vj_net_response_frame_for_request_with_headers(
    int64_t server_id, int64_t conn_id, int64_t request_bits,
    const VjNativeString* header_lines);
int64_t vj_net_request_frame_with_middleware_context(
    int64_t request_bits, int64_t method_bits, int64_t middleware_path_bits);
int64_t vj_net_request_frame_with_route_context(
    int64_t request_bits, int64_t method_bits, int64_t base_url_bits,
    int64_t route_path_bits, int64_t direct_bits);
int64_t vj_net_response_frame_with_request_context(
    int64_t response_bits, int64_t request_bits);
int64_t vj_net_response_frame_clone_with_api_headers(
    int64_t response_bits, int64_t request_id_bits);
int64_t vj_net_response_frame_clone_with_status(int64_t response_bits, int64_t status);
int64_t vj_net_response_frame_clone_with_header(
    int64_t response_bits, int64_t name_bits, int64_t value_bits);
int64_t vj_net_response_frame_reply_json(int64_t response_bits, int64_t body_bits,
                                         int64_t suppress_response_body);
int64_t vj_net_response_frame_reply_json_with_api_headers(
    int64_t response_bits, int64_t body_bits);
VjNativeString* vj_net_get_header(const VjNativeString* event_json, const VjNativeString* name);
bool vj_net_server_stop(int64_t server_id);
bool vj_net_shutdown_requested(void);
VjNativeString* vj_net_last_error(void);
bool vj_net_ws_send(int64_t server_id, int64_t conn_id, const VjNativeString* data);
bool vj_net_serve_dir(int64_t server_id, int64_t conn_id, const VjNativeString* uri_prefix,
                      const VjNativeString* dir_path);
VjNativeString* vj_net_url_parse(const VjNativeString* url);
VjNativeString* vj_net_encode_url(const VjNativeString* value);
VjNativeString* vj_net_decode_url(const VjNativeString* value);
int64_t vj_net_tcp_connect(const VjNativeString* url);
bool vj_net_tcp_send(int64_t conn_id, const VjNativeString* data);
VjNativeString* vj_net_tcp_recv(int64_t conn_id, int64_t timeout_ms);
bool vj_net_tcp_close(int64_t conn_id);
bool vj_net_set_keepalive(int64_t enabled);
bool vj_net_set_keepalive_timeout(int64_t timeout_ms);
VjNativeString* vj_net_pool_stats(void);
bool vj_net_init_tls(const VjNativeString* cert, const VjNativeString* key);
int64_t vj_net_listen_tls(const VjNativeString* url);
int64_t vj_net_create_redirect(const VjNativeString* http_url, const VjNativeString* https_url);
int64_t vj_net_rate_limit_check(const VjNativeString* ip, int64_t window_ms,
                                int64_t max_requests);
bool vj_net_rate_limit_exceeded(const VjNativeString* ip, int64_t window_ms,
                                int64_t max_requests);
int64_t vj_net_rate_limit_default_max_requests(void);
int64_t vj_net_rate_limit_reset(const VjNativeString* ip);
int64_t vj_net_rate_limit_check_request(int64_t request_bits, int64_t window_ms,
                                        int64_t max_requests);
bool vj_net_rate_limit_exceeded_request(int64_t request_bits, int64_t window_ms,
                                        int64_t max_requests);
int64_t vj_net_rate_limit_reset_request(int64_t request_bits);
bool vj_net_server_reply_gzip(int64_t server_id, int64_t conn_id, int64_t status,
                              const VjNativeString* headers, const VjNativeString* body,
                              int64_t gzip_level);
bool vj_net_server_reply_gzip_head(int64_t server_id, int64_t conn_id, int64_t status,
                                   const VjNativeString* headers, const VjNativeString* body,
                                   int64_t gzip_level);
bool vj_net_response_sent(int64_t server_id, int64_t conn_id);
bool vj_net_response_reset(int64_t server_id, int64_t conn_id);
bool vj_net_response_mark_sent(int64_t server_id, int64_t conn_id);
int64_t vj_net_response_state(int64_t server_id, int64_t conn_id);
VjNativeString* vj_net_response_headers(int64_t server_id, int64_t conn_id);
VjNativeString* vj_net_response_body(int64_t server_id, int64_t conn_id);
int64_t vj_net_response_status(int64_t server_id, int64_t conn_id);


// ============================================================================
// JSON Functions
// ============================================================================
VjNativeString* vj_builtin_json_parse(const VjNativeString* json);
VjNativeString* vj_builtin_json_stringify(const VjNativeString* json);
VjNativeString* vj_builtin_json_pretty(const VjNativeString* json);
bool vj_builtin_json_is_valid(const VjNativeString* json);
VjNativeString* vj_builtin_json_get(const VjNativeString* json, const VjNativeString* path);
int64_t vj_builtin_json_get_int(const VjNativeString* json, const VjNativeString* path);
VjNativeString* vj_builtin_json_set(const VjNativeString* json, const VjNativeString* key,
                                    const VjNativeString* value);
bool vj_builtin_json_has(const VjNativeString* json, const VjNativeString* key);
VjNativeString* vj_builtin_json_keys(const VjNativeString* json);
VjNativeString* vj_builtin_json_values(const VjNativeString* json);
VjNativeString* vj_builtin_json_remove(const VjNativeString* json, const VjNativeString* key);
int64_t vj_builtin_json_length(const VjNativeString* json);
VjNativeString* vj_builtin_json_type(const VjNativeString* json);
VjNativeString* vj_builtin_json_merge(const VjNativeString* a, const VjNativeString* b);
VjNativeString* vj_builtin_json_array_get(const VjNativeString* arr, int64_t index);
VjNativeString* vj_builtin_json_array_push(const VjNativeString* arr,
                                           const VjNativeString* value);
VjNativeString* vj_builtin_json_array_set(const VjNativeString* arr, int64_t index,
                                          const VjNativeString* value);

int64_t vj_builtin_json_parse_value(const VjNativeString* json);
int64_t vj_builtin_json_clone_value(int64_t value_bits);
int64_t vj_builtin_json_merge_value(int64_t base_bits, int64_t override_bits);
VjNativeString* vj_builtin_json_stringify_value(int64_t value_bits);
int64_t vj_builtin_json_object_new_value(void);
int64_t vj_builtin_json_static_object_new(void);
int64_t vj_builtin_json_as_object(int64_t value_bits);
int64_t vj_builtin_json_array_new_value(void);
VjNativeString* vj_builtin_json_value_type(int64_t value_bits);
VjNativeString* vj_builtin_json_node_type(int64_t value_bits);
VjNativeString* vj_builtin_json_text_value(int64_t value_bits);
bool vj_builtin_json_object_set_value(int64_t obj_bits, const VjNativeString* key,
                                      int64_t value_bits);
bool vj_builtin_json_static_object_set(int64_t obj_bits, const VjNativeString* key,
                                       int64_t value_bits);
bool vj_builtin_json_static_object_set_string(int64_t obj_bits, const VjNativeString* key,
                                              const VjNativeString* value);
bool vj_builtin_json_static_object_set_int_string(int64_t obj_bits,
                                                  const VjNativeString* key, int64_t value);
bool vj_builtin_json_static_object_set_array(int64_t obj_bits, const VjNativeString* key,
                                             int64_t array_bits);
int64_t vj_builtin_json_object_get_value(int64_t obj_bits, const VjNativeString* key);
int64_t vj_builtin_json_object_get_int_pair_default(
    int64_t obj_bits, const VjNativeString* first, const VjNativeString* second,
    int64_t default_value);
VjNativeString* vj_builtin_json_object_get_string(int64_t obj_bits, const VjNativeString* key);
VjNativeString* vj_builtin_json_object_get_text(int64_t obj_bits, const VjNativeString* key);
VjNativeString* vj_builtin_json_object_get_text_insensitive(
    int64_t obj_bits, const VjNativeString* key);
VjNativeString* vj_builtin_json_object_get_string_default(
    int64_t obj_bits, const VjNativeString* key, const VjNativeString* fallback);
int64_t vj_builtin_json_object_get_int(int64_t obj_bits, const VjNativeString* key);
bool vj_builtin_json_object_get_bool(int64_t obj_bits, const VjNativeString* key);
int64_t vj_builtin_json_object_get_object(int64_t obj_bits, const VjNativeString* key);
int64_t vj_builtin_json_object_get_array(int64_t obj_bits, const VjNativeString* key);
int64_t vj_builtin_json_object_keys_value(int64_t obj_bits);
int64_t vj_builtin_json_object_key_count(int64_t obj_bits);
bool vj_builtin_json_object_has_value(int64_t obj_bits, const VjNativeString* key);
bool vj_builtin_json_object_remove_value(int64_t obj_bits, const VjNativeString* key);
bool vj_builtin_json_array_push_value(int64_t arr_bits, int64_t value_bits);
int64_t vj_builtin_json_array_get_value(int64_t arr_bits, int64_t index);
VjNativeString* vj_builtin_json_array_get_string(int64_t arr_bits, int64_t index);
int64_t vj_builtin_json_array_get_int(int64_t arr_bits, int64_t index);
bool vj_builtin_json_array_get_bool(int64_t arr_bits, int64_t index);
int64_t vj_builtin_json_array_get_object(int64_t arr_bits, int64_t index);
int64_t vj_builtin_json_array_get_array(int64_t arr_bits, int64_t index);
bool vj_builtin_json_array_set_value(int64_t arr_bits, int64_t index, int64_t value_bits);
int64_t vj_builtin_json_array_length_value(int64_t arr_bits);
int64_t vj_builtin_json_array_slice_value(int64_t arr_bits, int64_t start, int64_t end);
int64_t vj_builtin_json_get_value_path(int64_t root_bits, const VjNativeString* path);
VjNativeString* vj_builtin_json_get_string_path(int64_t root_bits, const VjNativeString* path);
int64_t vj_builtin_json_get_int_path(int64_t root_bits, const VjNativeString* path);
bool vj_builtin_json_get_bool_path(int64_t root_bits, const VjNativeString* path);
int64_t vj_builtin_json_get_object_path(int64_t root_bits, const VjNativeString* path);
int64_t vj_builtin_json_get_array_path(int64_t root_bits, const VjNativeString* path);

// Dispatch / dynamic handler builtins.
bool vj_call_handler(const VjNativeString* handler_name, int64_t arg_count, ...);
bool vj_call_fn(int64_t callable_bits, int64_t arg_count, ...);
bool vj_call_fn3(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                 int64_t third_bits);
bool vj_call_fn4(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                 int64_t third_bits, int64_t fourth_bits);
int64_t vj_call_value(int64_t callable_bits, int64_t arg_count, ...);
bool vj_handler_exists(const VjNativeString* handler_name);
bool vj_dispatch_error_has(void);
VjNativeString* vj_dispatch_error_kind(void);
int64_t vj_dispatch_error_code(void);
VjNativeString* vj_dispatch_error_code_name(void);
VjNativeString* vj_dispatch_error_message(void);
VjNativeString* vj_dispatch_error_file(void);
int64_t vj_dispatch_error_line(void);
bool vj_dispatch_error_clear(void);

#define VJ_NATIVE_CLOSURE_MAX_CAPTURES 16
void* vj_closure_cell_new(void);
// Compiler-owned lexical cells have an independent lease until scope restore.
void* vj_closure_cell_new_scoped(void);
void* vj_closure_cell_scope_mark(void);
void* vj_closure_cell_scope_swap(void* cells);
void vj_closure_cell_scope_restore(void* mark);
void vj_closure_cell_store(void* cell, int64_t value);
size_t vj_closure_runtime_live_cells(void);
size_t vj_closure_runtime_live_envs(void);
void vj_closure_runtime_cleanup(void);
void vj_closure_retain(void* callable);
void vj_closure_release(void* callable);
void* vj_closure_pack(void* fn, int64_t cap_count, const int64_t* caps);
void* vj_closure_pack_owned(void* fn, int64_t cap_count, const int64_t* caps,
                            int64_t owned_slot_mask);
void* vj_closure_pack_typed(void* fn, int64_t cap_count, const int64_t* caps,
                           int64_t owned_slot_mask, uint64_t signature);
int64_t vj_closure_call(void* callable, int64_t user_arg_count, int64_t a0, int64_t a1, int64_t a2,
                        int64_t a3, int64_t a4, int64_t a5);
int64_t vj_closure_call_values(void* callable, int64_t user_arg_count,
                               const int64_t* user_args);
int64_t vj_closure_call_values_typed(void* callable, int64_t user_arg_count,
                                    const int64_t* user_args, uint64_t signature);

/** Native interface dispatch entry used by LLVM lowering. */
int64_t vj_native_interface_call_values(void* interface_value, int64_t interface_id,
                                        int64_t method_index, int64_t arg_count,
                                        const int64_t* args);
int64_t vj_native_interface_call_values_dynamic(void* interface_value, int64_t interface_id,
                                                int64_t method_index, int64_t arg_count,
                                                const int64_t* args);
void* vj_native_interface_wrap(int64_t concrete, int64_t interface_id,
                               int64_t method_count, void* const* methods);
void vj_native_interface_release(void* interface_value);

// Database builtins (handle-based wrappers for native executables).
int64_t vj_native_db_connect(const VjNativeString* url);
int64_t vj_native_db_connect_checked(const VjNativeString* url);
int64_t vj_native_db_exec_checked(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_exec_params_checked(int64_t conn_id, const VjNativeString* sql,
                                         int64_t params_bits);
int64_t vj_native_db_query_checked(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_query_params_checked(int64_t conn_id, const VjNativeString* sql,
                                          int64_t params_bits);
int64_t vj_native_db_close(int64_t conn_id);
VjNativeString* vj_native_db_error(int64_t conn_id);
VjNativeString* vj_native_db_version(int64_t conn_id);
int64_t vj_native_db_exec(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_exec_params(int64_t conn_id, const VjNativeString* sql,
                                 int64_t params_bits);
int64_t vj_native_db_last_insert_id(int64_t conn_id);
int64_t vj_native_db_query(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_query_async(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_query_url_async(const VjNativeString* url,
                                     const VjNativeString* sql);
int64_t vj_native_db_query_url_params_async(const VjNativeString* url,
                                            const VjNativeString* sql,
                                            int64_t params_bits);
int64_t vj_native_db_query_url_params_i64_pair_async(
    const VjNativeString* url, const VjNativeString* sql,
    int64_t first, int64_t second);
int64_t vj_native_db_query_params_async(int64_t conn_id, const VjNativeString* sql,
                                         int64_t params_bits);
int64_t vj_native_db_query_params_i64_pair_async(int64_t conn_id, const VjNativeString* sql,
                                                  int64_t first, int64_t second);
int64_t vj_native_db_exec_async(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_exec_url_async(const VjNativeString* url,
                                    const VjNativeString* sql);
int64_t vj_native_db_exec_url_params_async(const VjNativeString* url,
                                           const VjNativeString* sql,
                                           int64_t params_bits);
int64_t vj_native_db_query_params(int64_t conn_id, const VjNativeString* sql,
                                  int64_t params_bits);
int64_t vj_native_db_query_params_string_single(int64_t conn_id, const VjNativeString* sql,
                                                const VjNativeString* value);
int64_t vj_native_db_query_params_i64_single(int64_t conn_id, const VjNativeString* sql,
                                            int64_t value);
int64_t vj_native_db_query_params_i64_pair(int64_t conn_id, const VjNativeString* sql,
                                           int64_t first, int64_t second);
int64_t vj_native_db_next(int64_t result_id);
int64_t vj_native_db_next_checked(int64_t result_id);
int64_t vj_native_db_result_free(int64_t result_id);
int64_t vj_native_db_col_count(int64_t result_id);
VjNativeString* vj_native_db_col_name(int64_t result_id, int64_t col);
VjNativeString* vj_native_db_get_str(int64_t result_id, int64_t col);
int64_t vj_native_db_get_str_checked(int64_t result_id, int64_t col);
int64_t vj_native_db_get_int(int64_t result_id, int64_t col);
int64_t vj_native_db_get_int_checked(int64_t result_id, int64_t col);
int64_t vj_native_db_get_double_checked(int64_t result_id, int64_t col);
int64_t vj_native_db_get_bool_checked(int64_t result_id, int64_t col);
int64_t vj_native_db_get_blob_checked(int64_t result_id, int64_t col);
int64_t vj_native_db_begin(int64_t conn_id);
int64_t vj_native_db_commit(int64_t conn_id);
int64_t vj_native_db_rollback(int64_t conn_id);
size_t vj_native_db_active_handle_count(void);
void vj_native_db_cleanup(void);
// Public pool
int64_t vj_native_db_pool_create(const VjNativeString* url, int64_t min_conn, int64_t max_conn);
int64_t vj_native_db_pool_acquire(int64_t pool_id);
int64_t vj_native_db_pool_release(int64_t pool_id, int64_t conn_id);
int64_t vj_native_db_pool_destroy(int64_t pool_id);
int64_t vj_native_db_is_pool(int64_t handle);
// Public statements
int64_t vj_native_db_prepare(int64_t conn_id, const VjNativeString* sql);
int64_t vj_native_db_stmt_exec(int64_t stmt_id);
int64_t vj_native_db_stmt_exec_params(int64_t stmt_id, int64_t params_bits);
int64_t vj_native_db_stmt_query(int64_t stmt_id);
int64_t vj_native_db_stmt_query_params(int64_t stmt_id, int64_t params_bits);
int64_t vj_native_db_stmt_free(int64_t stmt_id);
int64_t vj_native_db_is_statement(int64_t stmt_id);

// Crypto builtins for native executables.
VjNativeString* vj_crypto_sha256_hex(const VjNativeString* data);
VjNativeString* vj_crypto_bcrypt_hash(const VjNativeString* password, int64_t work_factor);
int64_t vj_crypto_bcrypt_verify(const VjNativeString* password, const VjNativeString* hash);
VjNativeString* vj_crypto_ed25519_keypair(void);
VjNativeString* vj_crypto_jwt_sign_eddsa(const VjNativeString* sk_hex, const VjNativeString* payload,
                                       const VjNativeString* header_json);
VjNativeString* vj_crypto_jwt_header_kid(const VjNativeString* jwt);
VjNativeString* vj_crypto_jwt_payload_json(const VjNativeString* jwt);
int64_t vj_crypto_jwt_verify_eddsa(const VjNativeString* pk_hex, const VjNativeString* jwt);
int64_t vj_crypto_jwt_validate_eddsa(const VjNativeString* pk_hex, const VjNativeString* jwt,
                                     int64_t now_unix, const VjNativeString* expected_iss,
                                     const VjNativeString* expected_aud, int64_t leeway_sec,
                                     int64_t require_exp);
int64_t vj_crypto_jwt_verify_hs256(const VjNativeString* secret, const VjNativeString* jwt);
int64_t vj_crypto_jwt_verify_hs384(const VjNativeString* secret, const VjNativeString* jwt);
int64_t vj_crypto_jwt_verify_hs512(const VjNativeString* secret, const VjNativeString* jwt);
int64_t vj_crypto_jwt_verify_rs256(const VjNativeString* pem, const VjNativeString* jwt);
VjNativeString* vj_crypto_jwt_sign_rs256(const VjNativeString* pem, const VjNativeString* password,
                                       const VjNativeString* payload,
                                       const VjNativeString* header_json);
VjNativeString* vj_crypto_rsa_oaep_encrypt(const VjNativeString* pem, const VjNativeString* plaintext,
                                           const VjNativeString* label);
VjNativeString* vj_crypto_rsa_oaep_decrypt(const VjNativeString* pem, const VjNativeString* password,
                                           const VjNativeString* ciphertext_b64,
                                           const VjNativeString* label);
VjNativeString* vj_crypto_rsa_oaep_sha1_encrypt(const VjNativeString* pem,
                                                const VjNativeString* plaintext,
                                                const VjNativeString* label);
VjNativeString* vj_crypto_rsa_oaep_sha1_decrypt(const VjNativeString* pem,
                                                const VjNativeString* password,
                                                const VjNativeString* ciphertext_b64,
                                                const VjNativeString* label);
VjNativeString* vj_crypto_rsa_pkcs1_encrypt(const VjNativeString* pem,
                                             const VjNativeString* plaintext);
VjNativeString* vj_crypto_rsa_pkcs1_decrypt(const VjNativeString* pem, const VjNativeString* password,
                                            const VjNativeString* ciphertext_b64);

// ID generation (modern-uuid).
VjNativeString* vj_crypto_nanoid(void);
VjNativeString* vj_crypto_uuid(void);

// CSPRNG random bytes → Bytes handle (any).
int64_t vj_crypto_random_bytes_native(int64_t length);

// Regex builtins for native executables (std.re handle ABI).
int64_t vj_regex_new(const VjNativeString* pattern, int64_t flags);
bool vj_regex_test(int64_t handle, const VjNativeString* input);
bool vj_regex_free(int64_t handle);
VjNativeString* vj_regex_match(int64_t handle, const VjNativeString* input);
int64_t vj_regex_find_all(int64_t handle, const VjNativeString* input);
VjNativeString* vj_regex_replace(int64_t handle, const VjNativeString* input,
                                 const VjNativeString* replacement);
VjNativeString* vj_regex_replace_all(int64_t handle, const VjNativeString* input,
                                     const VjNativeString* replacement);
int64_t vj_regex_split(int64_t handle, const VjNativeString* input);

// Markdown builtins for native executables.
VjNativeString* vj_markdown_render_html(const VjNativeString* source);

// Internal boxing helpers used by LLVM native lowering for `any`.
int64_t vj_box_string_value(const VjNativeString* value);
int64_t vj_box_int_value(int64_t value);
int64_t vj_box_any_value_bits(int64_t bits);

}

#endif // VJ_NATIVE_RUNTIME_HPP
