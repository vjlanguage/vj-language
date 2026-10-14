#pragma once

#include <stdint.h>
#include "vj/runtime/vj_native_runtime_object_impl.hpp"

struct VjNativeString;

namespace vj::runtime {

int64_t rt_object_new_impl(int64_t field_count);
int64_t rt_object_new_typed_impl(int64_t field_count, int64_t type_id);
int64_t rt_object_new_typed_init_fields_impl(int64_t field_count, int64_t type_id,
                                              const int64_t* values);
int64_t rt_object_field_count_impl(int64_t handle);
int64_t rt_object_type_id_impl(int64_t handle);
VjNativeString* rt_object_get_field_name_impl(int64_t handle, int64_t field_index);
int64_t rt_object_set_field_name_impl(int64_t handle, int64_t field_index, const char* name);
int64_t rt_object_get_field_by_name_impl(int64_t handle, const VjNativeString* name);
int64_t rt_object_get_field_impl(int64_t handle, int64_t field_index);
int64_t rt_object_get_field_typed_impl(int64_t handle, int64_t field_index, int64_t type_id);
int64_t rt_object_get_field_shape_guard_impl(int64_t handle, int64_t field_index,
                                             int64_t type_id);
int64_t rt_http_request_frame_new_impl(int64_t type_id, VjNativeLazyFieldLoader loader,
                                       VjNativeLazyFieldLengthLoader length_loader,
                                       VjNativeLazyHeaderLoader header_loader,
                                       VjNativeLazyQueryLoader query_loader,
                                       VjNativeLazyObjectDestroyer destroyer, void* context);
int64_t rt_http_request_frame_get_field_impl(int64_t handle, int64_t field_index,
                                             int64_t type_id);
int64_t rt_http_request_frame_get_field_length_impl(int64_t handle, int64_t field_index,
                                                    int64_t type_id);
VjNativeString* rt_http_request_frame_get_header_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* rt_http_request_frame_get_header_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
bool rt_http_request_frame_header_has_trimmed_text_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* rt_http_request_frame_get_query_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* rt_http_request_frame_get_param_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* rt_http_request_frame_get_param_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
int64_t rt_http_request_frame_get_query_positive_int_impl(
    int64_t handle, const VjNativeString* name, int64_t fallback);
bool rt_object_mark_http_request_frame_impl(int64_t handle, int64_t shape_id);
int64_t rt_http_response_frame_get_field_impl(int64_t handle, int64_t field_index,
                                              int64_t type_id);
bool rt_object_mark_http_response_frame_impl(int64_t handle, int64_t shape_id);
int64_t rt_value_is_type_impl(int64_t value_bits, int64_t type_id);
int64_t rt_object_set_field_impl(int64_t handle, int64_t field_index, int64_t value);
int64_t rt_object_init_fields_impl(int64_t handle, const int64_t* values, int64_t field_count);

}  // namespace vj::runtime
