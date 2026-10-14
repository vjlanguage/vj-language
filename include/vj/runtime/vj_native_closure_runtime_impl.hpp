#pragma once

#include <stdint.h>

namespace vj::runtime {
bool native_closure_env_signature_impl(const void* callable, uint64_t* signature);

bool native_closure_env_is_impl(const void* ptr);
size_t native_closure_runtime_live_envs_impl(void);
void* native_closure_env_function_impl(void* ptr);
bool native_closure_env_capture_info_impl(void* ptr, void** fn, const int64_t** caps,
                                          int64_t* cap_count);
void* native_callable_storage_pointer_impl(int64_t value);
void native_cleanup_if_no_async_roots_impl(void);

const char* native_closure_dispatch_callable_symbol_impl(void* callable);
bool native_closure_lookup_dispatch_signature_impl(const char* name, int64_t* param_count,
                                                   bool* is_variadic,
                                                   uint64_t* encoded_signature);
bool native_closure_dispatch_word_is_boxed_int_impl(uint64_t word);
bool native_closure_dispatch_word_is_boxed_string_impl(uint64_t word);
uint64_t native_closure_dispatch_word_normalize_pointer_impl(uint64_t word);
bool native_closure_abi_dispatch_signature_impl(void* fn, int64_t arg_count,
                                               const uint64_t* args, uint64_t encoded_signature,
                                               uint64_t* out_result);
bool native_closure_invoke_mixed_category_fn_impl(void* fn, int64_t arg_count,
                                                  const uint64_t* args, uint64_t encoded_signature,
                                                  int64_t* out_result);
int64_t native_closure_track_and_return_value_impl(int64_t value_bits);
void native_closure_argument_scope_begin_impl(const int64_t* values, int64_t count);
void native_closure_argument_scope_end_impl(const int64_t* values, int64_t count);
// Source-produced packed-value entries validate before creating argument roots.
// Promise hosts consume the error value without unwinding their scheduler.
int64_t native_closure_scalar_arguments_error_impl(void* callable, const int64_t* values,
                                                   int64_t count);
void native_closure_validate_scalar_arguments_impl(void* callable, const int64_t* values,
                                                   int64_t count);
int64_t native_closure_array_new_impl(void);
int64_t native_closure_array_push_impl(int64_t array, int64_t value);
int64_t native_closure_unbox_int_impl(int64_t value_bits);
const char* native_closure_unbox_string_impl(int64_t value_bits);
int64_t native_closure_call_values_runtime_impl(void* callable, int64_t user_arg_count,
                                                const int64_t* user_args,
                                                bool user_args_are_packed,
                                                const uint64_t* caller_signature = nullptr);

}  // namespace vj::runtime
