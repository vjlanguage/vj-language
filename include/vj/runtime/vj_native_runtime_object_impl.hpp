#pragma once

#include <stdint.h>

#include "vj_http_execution_frame.hpp"

struct VjNativeString;
struct NativeJsonResponseField;
struct NativeHttpResponseHeader;

extern "C" vj::runtime::VjHttpRequestFrame* vj_net_http_direct_request_frame(
    int64_t handle);
extern "C" vj::runtime::VjHttpResponseSink* vj_net_http_direct_response_sink(
    int64_t handle);
extern "C" int64_t vj_net_http_integrated_response_set_api_headers(
    int64_t handle);
extern "C" void vj_net_http_direct_capability_scope_enter(
    vj::runtime::VjHttpRequestFrame* frame,
    vj::runtime::VjHttpResponseSink* sink);
extern "C" void vj_net_http_direct_capability_scope_leave(void);

using VjNativeLazyFieldLoader = int64_t (*)(void* context, int64_t field_index);
using VjNativeLazyFieldLengthLoader = int64_t (*)(void* context, int64_t field_index);
using VjNativeLazyHeaderLoader = VjNativeString* (*)(void* context,
                                                      const VjNativeString* name,
                                                      bool trim);
using VjNativeLazyQueryLoader = VjNativeString* (*)(void* context,
                                                     const VjNativeString* name);
using VjNativeLazyObjectDestroyer = void (*)(void* context);

namespace vj::runtime {

int64_t native_box_string_value_impl(const VjNativeString* value);
// Temporary owner-local handles used only by the generated managed-middleware
// frame bridge. They are deliberately not VJ object handles: the runtime
// recognizes them before entering the generic object path and retires them at
// the end of the synchronous bridge call.
int64_t native_rt_http_managed_request_token_frame(int64_t handle);
int64_t native_rt_http_managed_response_token_frame(int64_t handle);
int64_t native_rt_http_managed_request_token_create(
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink);
int64_t native_rt_http_managed_response_token_create(
    VjHttpRequestFrame* frame, VjHttpResponseSink* sink);
void native_rt_http_managed_tokens_release(int64_t request_handle,
                                           int64_t response_handle);
int64_t native_rt_http_managed_request_field(int64_t handle, int64_t field_index);
int64_t native_rt_http_managed_request_field_length(int64_t handle, int64_t field_index);
VjNativeString* native_rt_http_managed_request_header(
    int64_t handle, const VjNativeString* name, bool trim);
VjNativeString* native_rt_http_managed_request_query(
    int64_t handle, const VjNativeString* name);
VjNativeString* native_rt_http_managed_request_id(int64_t handle);
int64_t native_rt_http_managed_response_field(int64_t handle, int64_t field_index);
int64_t native_rt_http_managed_response_set_status(int64_t handle, int64_t status);
int64_t native_rt_http_managed_response_set_header(
    int64_t handle, const VjNativeString* name, const VjNativeString* value);
int64_t native_rt_http_managed_response_set_api_headers(int64_t handle);
bool native_rt_http_managed_response_send_json(int64_t handle, int64_t data_bits);

int64_t native_rt_object_new_impl(int64_t field_count);
int64_t native_rt_object_new_typed_impl(int64_t field_count, int64_t type_id);
int64_t native_rt_object_new_typed_init_fields_impl(int64_t field_count, int64_t type_id,
                                                    const int64_t* values);
int64_t native_array_push_typed_fields_impl(int64_t handle, int64_t field_count,
                                            int64_t type_id, const int64_t* values);
int64_t native_array_push_typed_fields_raw_impl(int64_t handle, int64_t field_count,
                                                int64_t type_id, const int64_t* values,
                                                VjNativeString* const* raw_strings);
int64_t native_array_push_typed_db_row_impl(int64_t handle, int64_t result_id,
                                            int64_t field_count, int64_t type_id,
                                            const int64_t* field_specs);
int64_t native_array_push_typed_db_row_direct_impl(int64_t handle, int64_t result_id,
                                                   int64_t field_count, int64_t type_id,
                                                   const int64_t* field_specs);
int64_t native_array_enable_typed_db_row_stream_impl(int64_t handle, int64_t field_count,
                                                     int64_t type_id,
                                                     const int64_t* field_specs);
int64_t native_rt_object_new_lazy_impl(int64_t field_count, int64_t type_id,
                                       VjNativeLazyFieldLoader loader,
                                       VjNativeLazyObjectDestroyer destroyer,
                                       void* context);
bool native_rt_object_get_lazy_context_impl(
    int64_t handle, VjNativeLazyFieldLoader loader, void** context);
int64_t native_rt_http_request_frame_new_impl(int64_t type_id, VjNativeLazyFieldLoader loader,
                                              VjNativeLazyFieldLengthLoader length_loader,
                                              VjNativeLazyHeaderLoader header_loader,
                                              VjNativeLazyQueryLoader query_loader,
                                              VjNativeLazyObjectDestroyer destroyer,
                                              void* context);
int64_t native_rt_object_field_count_impl(int64_t handle);
int64_t native_rt_object_type_id_impl(int64_t handle);
VjNativeString* native_rt_object_get_field_name_impl(int64_t handle, int64_t field_index);
int64_t native_rt_object_set_field_name_impl(int64_t handle, int64_t field_index, const char* name);
int64_t native_rt_object_set_static_field_name_impl(int64_t handle, int64_t field_index,
                                                    const char* name);
int64_t native_rt_object_get_field_by_name_impl(int64_t handle, const VjNativeString* name);
int64_t native_rt_object_get_field_impl(int64_t handle, int64_t field_index);
int64_t native_rt_object_get_field_typed_impl(int64_t handle, int64_t field_index,
                                              int64_t type_id);
int64_t native_rt_object_get_field_shape_guard_impl(int64_t handle, int64_t field_index,
                                                    int64_t type_id);
int64_t native_rt_http_request_frame_get_field_impl(int64_t handle, int64_t field_index,
                                                    int64_t type_id);
int64_t native_rt_http_request_frame_get_field_length_impl(int64_t handle, int64_t field_index,
                                                           int64_t type_id);
bool native_rt_http_request_frame_get_secure_impl(int64_t handle, int64_t type_id);
bool native_rt_http_request_frame_hostname_is_local_impl(int64_t handle, int64_t type_id);
VjNativeString* native_rt_http_request_frame_get_header_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* native_rt_http_request_frame_get_header_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
bool native_rt_http_request_frame_header_has_trimmed_text_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* native_rt_http_request_frame_get_query_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* native_rt_http_request_frame_get_param_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
VjNativeString* native_rt_http_request_frame_get_param_trimmed_impl(
    int64_t handle, const VjNativeString* name, int64_t type_id);
int64_t native_rt_http_request_frame_get_query_positive_int_impl(
    int64_t handle, const VjNativeString* name, int64_t fallback);
VjNativeString* native_rt_http_request_frame_get_request_id_impl(int64_t handle,
                                                                  int64_t type_id);
bool native_rt_object_mark_http_request_frame_impl(int64_t handle, int64_t shape_id);
int64_t native_rt_http_response_frame_get_field_impl(int64_t handle, int64_t field_index,
                                                     int64_t type_id);
bool native_rt_http_response_frame_headers_sent_impl(int64_t handle);
int64_t native_rt_http_response_frame_clone_with_status_impl(int64_t handle, int64_t status);
int64_t native_rt_http_response_frame_clone_with_header_impl(
    int64_t handle, const VjNativeString* name, const VjNativeString* value);
int64_t native_rt_http_response_frame_clone_with_api_headers_impl(int64_t handle);
bool native_rt_http_response_frame_send_json_impl(int64_t handle, int64_t data_bits);
bool native_rt_http_response_frame_send_json_with_api_headers_impl(
    int64_t handle, int64_t data_bits);
bool native_rt_http_response_frame_send_json_fields_impl(
    int64_t handle, const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_http_response_frame_send_json_fields_with_status_impl(
    int64_t handle, int64_t status, const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_http_response_frame_send_json_fields_with_api_headers_impl(
    int64_t handle, const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_http_response_frame_send_json_fields_with_api_headers_and_status_impl(
    int64_t handle, int64_t status, const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_http_response_frame_send_json_fields_with_headers_impl(
    int64_t handle, const NativeHttpResponseHeader* headers, int64_t header_count,
    const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_http_response_frame_send_json_fields_with_headers_and_status_impl(
    int64_t handle, int64_t status, const NativeHttpResponseHeader* headers,
    int64_t header_count, const NativeJsonResponseField* fields, int64_t field_count);
bool native_rt_object_mark_http_response_frame_impl(int64_t handle, int64_t shape_id);
int64_t native_rt_value_is_type_impl(int64_t value_bits, int64_t type_id);
int64_t native_rt_object_set_field_impl(int64_t handle, int64_t field_index, int64_t value);
int64_t native_rt_object_init_fields_impl(int64_t handle, const int64_t* values,
                                          int64_t field_count);

}  // namespace vj::runtime
