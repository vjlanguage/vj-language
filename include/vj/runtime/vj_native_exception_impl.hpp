#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

void try_push_impl(void* jump_buffer);
void try_pop_impl(void);
int64_t exception_value_impl(void);
void clear_exception_impl(void);
void mark_exception_impl(void);
void mark_rethrow_after_pop_impl(void);
void rethrow_pending_impl(void);
void throw_impl(int64_t value_bits);
void throw_typed_impl(int64_t value_bits, int64_t type_hint);
void throw_fs_error_impl(int64_t error_object_handle, const VjNativeString* message);
void throw_db_error_impl(int64_t error_object_handle, const VjNativeString* message);
void throw_net_error_impl(int64_t error_object_handle, const VjNativeString* message);

}  // namespace vj::runtime
