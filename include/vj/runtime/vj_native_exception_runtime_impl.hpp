#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

void native_try_push_impl(void* jump_buffer);
void native_try_pop_impl(void);
int64_t native_exception_value_impl(void);
void native_clear_exception_impl(void);
void native_mark_exception_impl(void);
void native_mark_rethrow_after_pop_impl(void);
void native_rethrow_pending_impl(void);
void native_throw_impl(int64_t value_bits);
void native_throw_typed_impl(int64_t value_bits, int64_t type_hint);
void native_throw_fs_error_impl(int64_t error_object_handle, const VjNativeString* message);
void native_throw_db_error_impl(int64_t error_object_handle, const VjNativeString* message);
void native_throw_net_error_impl(int64_t error_object_handle, const VjNativeString* message);

}  // namespace vj::runtime
