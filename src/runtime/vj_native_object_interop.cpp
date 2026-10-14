/** @file vj_native_object_interop.cpp */
#include "vj/runtime/vj_native_object_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_rt_object_new(int64_t field_count) {
    return vj::runtime::rt_object_new_impl(field_count);
}

int64_t vj_rt_object_new_typed(int64_t field_count, int64_t type_id) {
    return vj::runtime::rt_object_new_typed_impl(field_count, type_id);
}


int64_t vj_rt_object_field_count(int64_t handle) {
    return vj::runtime::rt_object_field_count_impl(handle);
}

int64_t vj_rt_object_type_id(int64_t handle) {
    return vj::runtime::rt_object_type_id_impl(handle);
}

VjNativeString* vj_rt_object_get_field_name(int64_t handle, int64_t field_index) {
    return vj::runtime::rt_object_get_field_name_impl(handle, field_index);
}

int64_t vj_rt_object_set_field_name(int64_t handle, int64_t field_index, const char* name) {
    return vj::runtime::rt_object_set_field_name_impl(handle, field_index, name);
}

int64_t vj_rt_object_set_static_field_name(int64_t handle, int64_t field_index,
                                           const char* name) {
    return vj::runtime::native_rt_object_set_static_field_name_impl(handle, field_index, name);
}

int64_t vj_rt_object_get_field_by_name(int64_t handle, const VjNativeString* name) {
    return vj::runtime::rt_object_get_field_by_name_impl(handle, name);
}

int64_t vj_rt_object_get_field(int64_t handle, int64_t field_index) {
    return vj::runtime::rt_object_get_field_impl(handle, field_index);
}

int64_t vj_rt_object_get_field_typed(int64_t handle, int64_t field_index, int64_t type_id) {
    return vj::runtime::rt_object_get_field_typed_impl(handle, field_index, type_id);
}

int64_t vj_rt_object_get_field_shape_guard(int64_t handle, int64_t field_index, int64_t type_id) {
    return vj::runtime::rt_object_get_field_shape_guard_impl(handle, field_index, type_id);
}

int64_t vj_rt_http_request_frame_get_field(int64_t handle, int64_t field_index,
                                           int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_field_impl(handle, field_index, type_id);
}

int64_t vj_rt_http_request_frame_get_field_length(int64_t handle, int64_t field_index,
                                                  int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_field_length_impl(handle, field_index, type_id);
}

bool vj_rt_http_request_frame_get_secure(int64_t handle, int64_t type_id) {
    return vj::runtime::native_rt_http_request_frame_get_secure_impl(handle, type_id);
}

bool vj_rt_http_request_frame_hostname_is_local(int64_t handle, int64_t type_id) {
    return vj::runtime::native_rt_http_request_frame_hostname_is_local_impl(handle, type_id);
}

VjNativeString* vj_rt_http_request_frame_get_header(int64_t handle,
                                                    const VjNativeString* name,
                                                    int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_header_impl(handle, name, type_id);
}

VjNativeString* vj_rt_http_request_frame_get_header_trimmed(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_header_trimmed_impl(handle, name, type_id);
}

bool vj_rt_http_request_frame_header_has_trimmed_text(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return vj::runtime::rt_http_request_frame_header_has_trimmed_text_impl(
        handle, name, type_id);
}

VjNativeString* vj_rt_http_request_frame_get_query(int64_t handle,
                                                    const VjNativeString* name,
                                                    int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_query_impl(handle, name, type_id);
}

VjNativeString* vj_rt_http_request_frame_get_param(int64_t handle,
                                                    const VjNativeString* name,
                                                    int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_param_impl(handle, name, type_id);
}

VjNativeString* vj_rt_http_request_frame_get_param_trimmed(
    int64_t handle, const VjNativeString* name, int64_t type_id) {
    return vj::runtime::rt_http_request_frame_get_param_trimmed_impl(handle, name, type_id);
}

int64_t vj_rt_http_request_frame_get_query_positive_int(
    int64_t handle, const VjNativeString* name, int64_t fallback) {
    return vj::runtime::rt_http_request_frame_get_query_positive_int_impl(
        handle, name, fallback);
}

VjNativeString* vj_rt_http_request_frame_get_request_id(int64_t handle, int64_t type_id) {
    return vj::runtime::native_rt_http_request_frame_get_request_id_impl(handle, type_id);
}

bool vj_rt_object_mark_http_request_frame(int64_t handle, int64_t shape_id) {
    return vj::runtime::rt_object_mark_http_request_frame_impl(handle, shape_id);
}

int64_t vj_rt_http_response_frame_get_field(int64_t handle, int64_t field_index,
                                            int64_t type_id) {
    return vj::runtime::rt_http_response_frame_get_field_impl(handle, field_index, type_id);
}

bool vj_rt_http_response_frame_headers_sent(int64_t handle) {
    return vj::runtime::native_rt_http_response_frame_headers_sent_impl(handle);
}

int64_t vj_rt_http_response_frame_clone_with_status(int64_t handle, int64_t status) {
    return vj::runtime::native_rt_http_response_frame_clone_with_status_impl(handle, status);
}

int64_t vj_rt_http_response_frame_clone_with_header(
    int64_t handle, const VjNativeString* name, const VjNativeString* value) {
    return vj::runtime::native_rt_http_response_frame_clone_with_header_impl(handle, name, value);
}

int64_t vj_rt_http_response_frame_clone_with_api_headers(int64_t handle) {
    return vj::runtime::native_rt_http_response_frame_clone_with_api_headers_impl(handle);
}

bool vj_rt_object_mark_http_response_frame(int64_t handle, int64_t shape_id) {
    return vj::runtime::rt_object_mark_http_response_frame_impl(handle, shape_id);
}

int64_t vj_rt_value_is_type(int64_t value_bits, int64_t type_id) {
    return vj::runtime::rt_value_is_type_impl(value_bits, type_id);
}

int64_t vj_rt_object_set_field(int64_t handle, int64_t field_index, int64_t value) {
    return vj::runtime::rt_object_set_field_impl(handle, field_index, value);
}

int64_t vj_rt_object_new_typed_init_fields(int64_t field_count, int64_t type_id,
                                            const int64_t* values) {
    return vj::runtime::rt_object_new_typed_init_fields_impl(field_count, type_id, values);
}

int64_t vj_rt_object_init_fields(int64_t handle, const int64_t* values, int64_t field_count) {
    return vj::runtime::rt_object_init_fields_impl(handle, values, field_count);
}
}
