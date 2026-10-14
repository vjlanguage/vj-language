/** @file vj_native_object.cpp */
#include "vj/runtime/vj_native_object_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"

namespace vj::runtime {

int64_t rt_object_new_impl(int64_t field_count) {
    return native_rt_object_new_impl(field_count);
}

int64_t rt_object_new_typed_impl(int64_t field_count, int64_t type_id) {
    return native_rt_object_new_typed_impl(field_count, type_id);
}


int64_t rt_object_new_typed_init_fields_impl(int64_t field_count, int64_t type_id,
                                              const int64_t* values) {
    return native_rt_object_new_typed_init_fields_impl(field_count, type_id, values);
}


int64_t rt_object_field_count_impl(int64_t handle) {
    return native_rt_object_field_count_impl(handle);
}

int64_t rt_object_type_id_impl(int64_t handle) {
    return native_rt_object_type_id_impl(handle);
}

VjNativeString* rt_object_get_field_name_impl(int64_t handle, int64_t field_index) {
    return native_rt_object_get_field_name_impl(handle, field_index);
}

int64_t rt_object_set_field_name_impl(int64_t handle, int64_t field_index, const char* name) {
    return native_rt_object_set_field_name_impl(handle, field_index, name);
}

int64_t rt_object_get_field_by_name_impl(int64_t handle, const VjNativeString* name) {
    return native_rt_object_get_field_by_name_impl(handle, name);
}

int64_t rt_object_get_field_impl(int64_t handle, int64_t field_index) {
    return native_rt_object_get_field_impl(handle, field_index);
}

int64_t rt_object_get_field_typed_impl(int64_t handle, int64_t field_index, int64_t type_id) {
    return native_rt_object_get_field_typed_impl(handle, field_index, type_id);
}

int64_t rt_object_get_field_shape_guard_impl(int64_t handle, int64_t field_index,
                                             int64_t type_id) {
    return native_rt_object_get_field_shape_guard_impl(handle, field_index, type_id);
}

int64_t rt_http_request_frame_new_impl(int64_t type_id, VjNativeLazyFieldLoader loader,
                                       VjNativeLazyFieldLengthLoader length_loader,
                                       VjNativeLazyHeaderLoader header_loader,
                                       VjNativeLazyQueryLoader query_loader,
                                       VjNativeLazyObjectDestroyer destroyer, void* context) {
    return native_rt_http_request_frame_new_impl(type_id, loader, length_loader, header_loader,
                                                 query_loader, destroyer, context);
}

int64_t rt_http_request_frame_get_field_impl(int64_t handle, int64_t field_index,
                                             int64_t type_id) {
    return native_rt_http_request_frame_get_field_impl(handle, field_index, type_id);
}

int64_t rt_http_request_frame_get_field_length_impl(int64_t handle, int64_t field_index,
                                                    int64_t type_id) {
    return native_rt_http_request_frame_get_field_length_impl(handle, field_index, type_id);
}

VjNativeString* rt_http_request_frame_get_header_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_header_impl(handle, name, type_id);
}

VjNativeString* rt_http_request_frame_get_header_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_header_trimmed_impl(handle, name, type_id);
}

bool rt_http_request_frame_header_has_trimmed_text_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_header_has_trimmed_text_impl(handle, name, type_id);
}

VjNativeString* rt_http_request_frame_get_query_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_query_impl(handle, name, type_id);
}

VjNativeString* rt_http_request_frame_get_param_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_param_impl(handle, name, type_id);
}

VjNativeString* rt_http_request_frame_get_param_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return native_rt_http_request_frame_get_param_trimmed_impl(handle, name, type_id);
}

int64_t rt_http_request_frame_get_query_positive_int_impl(
    int64_t handle, const VjNativeString* name, int64_t fallback) {
    return native_rt_http_request_frame_get_query_positive_int_impl(handle, name, fallback);
}

bool rt_object_mark_http_request_frame_impl(int64_t handle, int64_t shape_id) {
    return native_rt_object_mark_http_request_frame_impl(handle, shape_id);
}

int64_t rt_http_response_frame_get_field_impl(int64_t handle, int64_t field_index,
                                              int64_t type_id) {
    return native_rt_http_response_frame_get_field_impl(handle, field_index, type_id);
}

bool rt_object_mark_http_response_frame_impl(int64_t handle, int64_t shape_id) {
    return native_rt_object_mark_http_response_frame_impl(handle, shape_id);
}

int64_t rt_value_is_type_impl(int64_t value_bits, int64_t type_id) {
    return native_rt_value_is_type_impl(value_bits, type_id);
}

int64_t rt_object_set_field_impl(int64_t handle, int64_t field_index, int64_t value) {
    return native_rt_object_set_field_impl(handle, field_index, value);
}

int64_t rt_object_init_fields_impl(int64_t handle, const int64_t* values, int64_t field_count) {
    return native_rt_object_init_fields_impl(handle, values, field_count);
}

}  // namespace vj::runtime
